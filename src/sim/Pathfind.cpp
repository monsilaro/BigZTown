#include "sim/Pathfind.h"
#include "world/World.h"
#include "world/Tiles.h"
#include "core/Config.h"
#include <vector>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace {
    // flat-indexed A* scratch buffers, reused across calls to avoid allocation
    // churn. Cleared per-call by stamping a "generation" counter.
    struct AStarScratch {
        std::vector<float> gScore;
        std::vector<uint32_t> cameFrom; // flat index of predecessor
        std::vector<uint16_t> stamp;    // generation stamp: 0 = unvisited
        uint16_t gen = 0;
        std::vector<uint32_t> visited;  // nodes touched this call (to reset)
        void init() {
            size_t n = (size_t)MAP_W * MAP_H;
            gScore.assign(n, INFINITY);
            cameFrom.assign(n, 0xFFFFFFFFu);
            stamp.assign(n, 0);
            visited.reserve(1024);
        }
    };
    AStarScratch scratch;

    // binary-heap priority queue on flat index keyed by f
    struct PQ {
        std::vector<std::pair<float,uint32_t>> v; // (f, idx)
        void clear() { v.clear(); }
        bool empty() const { return v.empty(); }
        void push(float f, uint32_t idx) {
            v.emplace_back(f, idx);
            // sift up
            int i = (int)v.size() - 1;
            while (i > 0) {
                int p = (i - 1) / 2;
                if (v[p].first <= v[i].first) break;
                std::swap(v[p], v[i]); i = p;
            }
        }
        uint32_t pop() {
            uint32_t top = v[0].second;
            v[0] = v.back(); v.pop_back();
            int n = (int)v.size();
            int i = 0;
            while (true) {
                int l = 2*i+1, r = 2*i+2, s = i;
                if (l < n && v[l].first < v[s].first) s = l;
                if (r < n && v[r].first < v[s].first) s = r;
                if (s == i) break;
                std::swap(v[s], v[i]); i = s;
            }
            return top;
        }
    };
}

std::vector<TileCoord> findPath(const World& w, TileCoord start, TileCoord goal) {
    std::vector<TileCoord> out;
    if (!w.inBounds(start.x, start.y) || !w.inBounds(goal.x, goal.y)) return out;

    const uint32_t startIdx = tileIndex(start.x, start.y);
    const uint32_t goalIdx  = tileIndex(goal.x, goal.y);
    if (startIdx == goalIdx) return out; // excluding start

    // start must be walkable (citizen is standing there); goal must be walkable
    if (!w.isWalkable(start.x, start.y)) return out;
    if (!w.isWalkable(goal.x, goal.y)) return out;

    if (scratch.gScore.empty()) scratch.init();

    // bump generation; reset gScore for nodes visited last call
    scratch.gen++;
    if (scratch.gen == 0) { // overflow -> full reset
        std::fill(scratch.stamp.begin(), scratch.stamp.end(), 0);
        scratch.gen = 1;
    }
    scratch.visited.clear();

    auto markVisited = [&](uint32_t idx) { scratch.visited.push_back(idx); };
    auto isVisited = [&](uint32_t idx) { return scratch.stamp[idx] == scratch.gen; };
    auto setVisited = [&](uint32_t idx) { scratch.stamp[idx] = scratch.gen; };

    PQ pq;
    pq.clear();

    scratch.gScore[startIdx] = 0.0f;
    setVisited(startIdx); markVisited(startIdx);
    pq.push(0.0f, startIdx);

    const int dx[4] = {0, 1, 0, -1};
    const int dy[4] = {-1, 0, 1, 0};

    long expanded = 0;
    const long cap = (long)MAP_W * MAP_H;

    while (!pq.empty() && expanded < cap) {
        const uint32_t cur = pq.pop();
        if (cur == goalIdx) {
            // reconstruct
            uint32_t c = goalIdx;
            std::vector<TileCoord> rev;
            while (c != startIdx) {
                int cx = c % MAP_W;
                int cy = c / MAP_W;
                rev.push_back({ (int16_t)cx, (int16_t)cy });
                uint32_t pred = scratch.cameFrom[c];
                if (pred == 0xFFFFFFFFu) break;
                c = pred;
            }
            for (int i = (int)rev.size() - 1; i >= 0; --i) out.push_back(rev[i]);
            return out;
        }

        // lazy pop: skip if this entry is stale (gScore better via other path)
        const int cx = cur % MAP_W;
        const int cy = cur / MAP_W;

        for (int d = 0; d < 4; ++d) {
            const int nx = cx + dx[d];
            const int ny = cy + dy[d];
            if (!w.inBounds(nx, ny)) continue;
            if (!w.isWalkable(nx, ny)) continue;
            const uint32_t ni = tileIndex(nx, ny);
            const float tentative = scratch.gScore[cur] + 1.0f;
            if (!isVisited(ni) || tentative < scratch.gScore[ni]) {
                scratch.gScore[ni] = tentative;
                scratch.cameFrom[ni] = cur;
                setVisited(ni); markVisited(ni);
                const float h = (float)(std::abs(nx - goal.x) + std::abs(ny - goal.y));
                pq.push(tentative + h, ni);
            }
        }
        ++expanded;
    }
    return out; // unreachable
}

static bool walkableNeighbours(const World& w, int tx, int ty, TileCoord out[4], int& count) {
    count = 0;
    const int dx[4] = {0, 1, 0, -1};
    const int dy[4] = {-1, 0, 1, 0};
    for (int d = 0; d < 4; ++d) {
        const int nx = tx + dx[d];
        const int ny = ty + dy[d];
        if (w.isWalkable(nx, ny)) out[count++] = { (int16_t)nx, (int16_t)ny };
    }
    return count > 0;
}

bool findNearestResourceTarget(
    const World& w,
    TileCoord from,
    int matchResourceType,
    int radiusTiles,
    TileCoord& outTargetTile,
    TileCoord& outStandTile,
    std::vector<TileCoord>& outPath)
{
    outPath.clear();
    const TileType matchType = (matchResourceType == 0) ? TileType::Forest : TileType::StoneDeposit;

    // gather candidate resource tiles in radius around `from`, sorted by distance
    struct Cand { int dist; int idx; };
    std::vector<Cand> cands;
    int fx = from.x, fy = from.y;
    for (int dy = -radiusTiles; dy <= radiusTiles; ++dy) {
        for (int dx = -radiusTiles; dx <= radiusTiles; ++dx) {
            const int x = fx + dx, y = fy + dy;
            if (!w.inBounds(x, y)) continue;
            if (w.getTile(x, y) != matchType) continue;
            // skip depleted (shouldn't happen since depleted tiles convert)
            if (w.getRes(x, y) <= 0) continue;
            int dist = dx*dx + dy*dy;
            cands.push_back({ dist, tileIndex(x, y) });
        }
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b){ return a.dist < b.dist; });

    TileCoord nb[4]; int nbc = 0;
    for (const auto& c : cands) {
        const int cx = c.idx % MAP_W;
        const int cy = c.idx / MAP_W;
        if (!walkableNeighbours(w, cx, cy, nb, nbc)) continue;
        // try each walkable neighbour, nearest first
        // (nb is already in N/E/S/W order; pick the path that succeeds — shortest by A*)
        for (int i = 0; i < nbc; ++i) {
            auto p = findPath(w, from, nb[i]);
            if (!p.empty()) {
                outTargetTile = { (int16_t)cx, (int16_t)cy };
                outStandTile = nb[i];
                outPath = std::move(p);
                return true;
            }
        }
    }
    return false;
}

bool findNearestAdjacentReachable(
    const World& w,
    TileCoord from,
    int footprintTiles[], int footprintCount,
    TileCoord& outStandTile,
    std::vector<TileCoord>& outPath)
{
    outPath.clear();
    // collect unique walkable neighbours of all footprint tiles, nearest to `from` first
    struct Cand { int dist; TileCoord c; };
    std::vector<Cand> cands;
    auto pushUnique = [&](int x, int y){
        if (!w.isWalkable(x, y)) return;
        for (auto& c : cands) if (c.c.x == x && c.c.y == y) return;
        int dx = x - from.x, dy = y - from.y;
        cands.push_back({ dx*dx+dy*dy, { (int16_t)x, (int16_t)y } });
    };
    for (int i = 0; i < footprintCount; ++i) {
        const int idx = footprintTiles[i];
        const int tx = idx % MAP_W, ty = idx / MAP_W;
        pushUnique(tx, ty - 1);
        pushUnique(tx + 1, ty);
        pushUnique(tx, ty + 1);
        pushUnique(tx - 1, ty);
    }
    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b){ return a.dist < b.dist; });
    for (auto& c : cands) {
        auto p = findPath(w, from, c.c);
        if (!p.empty()) { outStandTile = c.c; outPath = std::move(p); return true; }
    }
    return false;
}
