#include "sim/Buildings.h"
#include "world/World.h"
#include "world/Tiles.h"
#include "core/Config.h"
#include <algorithm>

bool canPlaceFootprint(const World& w, int tx, int ty, int fw, int fh) {
    for (int dy = 0; dy < fh; ++dy) {
        for (int dx = 0; dx < fw; ++dx) {
            const int x = tx + dx, y = ty + dy;
            if (!w.inBounds(x, y)) return false;
            if (!w.isWalkable(x, y)) return false; // includes occupied check
            // also reject water/resource tiles even if "walkable" type wouldn't be
            TileType t = w.getTile(x, y);
            if (!isWalkableTile(t)) return false;
        }
    }
    return true;
}

void placeFootprint(World& w, int tx, int ty, int fw, int fh) {
    for (int dy = 0; dy < fh; ++dy)
        for (int dx = 0; dx < fw; ++dx)
            w.setOccupied(tx + dx, ty + dy, true);
}

void releaseFootprint(World& w, int tx, int ty, int fw, int fh) {
    for (int dy = 0; dy < fh; ++dy)
        for (int dx = 0; dx < fw; ++dx)
            w.setOccupied(tx + dx, ty + dy, false);
}

void footprintIndices(const Building& b, int outIndices[], int& outCount) {
    outCount = 0;
    for (int dy = 0; dy < b.h; ++dy)
        for (int dx = 0; dx < b.w; ++dx)
            outIndices[outCount++] = tileIndex(b.tx + dx, b.ty + dy);
}

static bool hasResourceWithinRadius(const World& w, int tx, int ty, int fw, int fh,
                                    int matchType, int radius) {
    const TileType match = (matchType == 0) ? TileType::Forest : TileType::StoneDeposit;
    // search a box around the footprint
    for (int dy = -radius; dy <= radius + fh - 1; ++dy) {
        for (int dx = -radius; dx <= radius + fw - 1; ++dx) {
            int x = tx + dx, y = ty + dy;
            if (!w.inBounds(x, y)) continue;
            if (w.getTile(x, y) == match) return true;
        }
    }
    return false;
}

bool findValidFootprintNear(const World& w, int nearX, int nearY,
                            int requireResourceType, int maxRadius,
                            int& outTx, int& outTy)
{
    const int fw = 2, fh = 2;
    // BFS by Chebyshev rings outward from (nearX,nearY)
    for (int r = 0; r <= maxRadius; ++r) {
        // collect candidates at ring r, prefer those closer to center (near)
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                if (std::max(std::abs(dx), std::abs(dy)) != r) continue; // ring only
                int tx = nearX + dx, ty = nearY + dy;
                if (!canPlaceFootprint(w, tx, ty, fw, fh)) continue;
                if (requireResourceType >= 0) {
                    if (!hasResourceWithinRadius(w, tx, ty, fw, fh, requireResourceType, ZONING_RADIUS))
                        continue;
                }
                outTx = tx; outTy = ty;
                return true;
            }
        }
    }
    return false;
}
