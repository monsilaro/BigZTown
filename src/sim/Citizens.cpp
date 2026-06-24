#include "sim/Citizens.h"
#include "core/Config.h"
#include "sim/Pathfind.h"
#include "render/TextureGen.h"
#include "sim/AutoBuilder.h"
#include <cmath>
#include <cstdlib>

void seedCitizens(std::vector<Citizen>& citizens, const World& world) {
    citizens.clear();
    Vector2 origin = worldCenterOf(world.origin);
    for (int i = 0; i < START_CITIZENS; ++i) {
        Citizen c;
        float a = (float)i * (6.2831853f / START_CITIZENS);
        c.pos = { origin.x + cosf(a)*TILE_SIZE, origin.y + sinf(a)*TILE_SIZE };
        c.state = JobState::Idle;
        citizens.push_back(c);
    }
}

static TileCoord citizenTile(const Citizen& c) {
    return tileAtWorld(c.pos.x, c.pos.y);
}

static bool moveTo(Vector2& pos, Vector2 target, float speedTilesPerSec, float dt) {
    const float speed = speedTilesPerSec * TILE_SIZE;
    float dx = target.x - pos.x;
    float dy = target.y - pos.y;
    float dist = sqrtf(dx*dx + dy*dy);
    float step = speed * dt;
    if (dist <= step || dist < MOVE_EPSILON) { pos = target; return true; }
    pos.x += dx / dist * step;
    pos.y += dy / dist * step;
    return false;
}

static void walkPath(Citizen& c, float dt) {
    while (!c.path.empty()) {
        Vector2 tgt = worldCenterOf(c.path.front());
        if (moveTo(c.pos, tgt, CITIZEN_SPEED, dt)) {
            c.path.erase(c.path.begin());
            continue;
        }
        return;
    }
}
// walk along path; returns true when the path is fully consumed (arrived)
static bool walkArrived(Citizen& c, float dt) {
    walkPath(c, dt);
    return c.path.empty();
}

// ---- nearest completed storehouse helpers ----
static int nearestStorehouse(const std::vector<Building>& buildings, Vector2 from) {
    int bestIdx = -1; float bestD = 1e30f;
    for (int i = 0; i < (int)buildings.size(); ++i) {
        const auto& b = buildings[i];
        if (b.type != BuildingType::Storehouse || !b.complete) continue;
        float bx = (b.tx + 1) * TILE_SIZE, by = (b.ty + 1) * TILE_SIZE;
        float dx = bx - from.x, dy = by - from.y;
        float d = dx*dx + dy*dy;
        if (d < bestD) { bestD = d; bestIdx = i; }
    }
    return bestIdx;
}

// path the citizen to a walkable tile adjacent to the given building footprint
static bool pathToBuildingAdjacent(Citizen& c, const World& world, const Building& b) {
    int indices[64]; int n = 0;
    footprintIndices(b, indices, n);
    TileCoord stand; std::vector<TileCoord> path;
    if (findNearestAdjacentReachable(world, citizenTile(c), indices, n, stand, path)) {
        c.path = std::move(path);
        return true;
    }
    return false;
}

// ---- job assignment ----
void assignBuildJobs(std::vector<Citizen>& citizens, AutoBuilder& autoBuilder) {
    if (autoBuilder.unassignedCount() == 0) return;
    for (int i = 0; i < (int)citizens.size(); ++i) {
        Citizen& c = citizens[i];
        if (c.buildTaskId >= 0) continue;
        if (c.state != JobState::Idle && c.state != JobState::Loitering) continue;
        int id = autoBuilder.claimTask(i);
        if (id < 0) break;
        c.buildTaskId = id;
        c.path.clear();
        c.carryAmount = 0;
        c.state = JobState::BuildFetch;
    }
}

void assignJobs(std::vector<Citizen>& citizens, std::vector<Building>& buildings) {
    for (auto& c : citizens) {
        if (c.buildTaskId >= 0) continue;                       // builder — leave alone
        if (c.state != JobState::Idle && c.state != JobState::Loitering) continue;
        if (c.assignedBuilding >= 0) continue;

        int bestIdx = -1; float bestD = 1e30f;
        for (int i = 0; i < (int)buildings.size(); ++i) {
            auto& b = buildings[i];
            if (!b.complete || !isHarvester(b.type)) continue;  // only finished harvesters
            if (b.workers >= WORKER_SLOTS) continue;
            float bx = (b.tx + b.w*0.5f) * TILE_SIZE;
            float by = (b.ty + b.h*0.5f) * TILE_SIZE;
            float dx = bx - c.pos.x, dy = by - c.pos.y;
            float d = dx*dx + dy*dy;
            if (d < bestD) { bestD = d; bestIdx = i; }
        }
        if (bestIdx >= 0) {
            c.assignedBuilding = bestIdx;
            buildings[bestIdx].workers++;
        } else {
            c.state = JobState::Loitering;
        }
    }
}

// ---- harvester helpers ----
static void tryFindResource(Citizen& c, const World& world, const Building& b) {
    TileCoord from = citizenTile(c);
    TileCoord targetTile, standTile;
    std::vector<TileCoord> path;
    int matchType = (b.harvests == ResourceType::Stone) ? 1 : 0;
    if (findNearestResourceTarget(world, from, matchType, RESOURCE_SEARCH_RADIUS,
                                  targetTile, standTile, path)) {
        c.targetResTile = tileIndex(targetTile.x, targetTile.y);
        c.path = std::move(path);
        c.state = JobState::GoToResource;
    }
}

static void tryFindStore(Citizen& c, const World& world, const std::vector<Building>& buildings) {
    int bestIdx = nearestStorehouse(buildings, c.pos);
    if (bestIdx < 0) return;
    if (pathToBuildingAdjacent(c, world, buildings[bestIdx]))
        c.state = JobState::GoToStore;
}

// ---- builder helpers ----
// path to a completed storehouse; returns true on success
static bool pathToStorehouse(Citizen& c, const World& world, const std::vector<Building>& buildings) {
    int bestIdx = nearestStorehouse(buildings, c.pos);
    if (bestIdx < 0) return false;
    return pathToBuildingAdjacent(c, world, buildings[bestIdx]);
}

// path to the construction site (walkable tile adjacent to the task footprint)
static bool pathToTaskSite(Citizen& c, const World& world, const BuildTask& t) {
    Building fake; fake.tx = t.tx; fake.ty = t.ty; fake.w = 2; fake.h = 2;
    return pathToBuildingAdjacent(c, world, fake);
}

// ---- main FSM ----
void updateCitizen(Citizen& c, float dt, World& world,
                   const std::vector<Building>& buildings, Economy& econ,
                   AutoBuilder& autoBuilder)
{
    // ---- builder branch (driven by buildTaskId) ----
    if (c.buildTaskId >= 0) {
        BuildTask* tp = autoBuilder.findTaskById(c.buildTaskId);
        if (!tp) {
            // task completed/removed -> back to idle
            c.buildTaskId = -1;
            c.carryAmount = 0;
            c.path.clear();
            c.state = JobState::Idle;
            return;
        }
        BuildTask& t = *tp;

        switch (c.state) {
        case JobState::BuildFetch: {
            if (c.carryAmount > 0) { c.state = JobState::BuildToSite; c.path.clear(); break; }
            if (c.path.empty()) {
                if (!pathToStorehouse(c, world, buildings)) {
                    // no storehouse yet — wait
                    break;
                }
            }
            if (walkArrived(c, dt)) {
                // arrived at storehouse: load up if wood available
                if (econ.wood > 0) {
                    int remaining = t.woodNeeded - t.woodDelivered;
                    int take = CARRY_CAPACITY < remaining ? CARRY_CAPACITY : remaining;
                    if (take > econ.wood) take = econ.wood;
                    econ.wood -= take;
                    c.carryAmount = take;
                    c.carrying = ResourceType::Wood;
                    c.state = JobState::BuildToSite;
                    c.path.clear();
                }
                // else: no wood in stock, idle here a moment and retry next tick
            }
            break;
        }
        case JobState::BuildToSite: {
            if (c.path.empty()) {
                if (!pathToTaskSite(c, world, t)) { break; } // can't reach yet
            }
            if (walkArrived(c, dt)) {
                c.state = JobState::BuildConstruct;
                c.timer = 0.0f;
            }
            break;
        }
        case JobState::BuildConstruct: {
            if (!t.materialsDone) {
                c.timer += dt;
                if (c.timer >= DELIVER_TIME) {
                    c.timer = 0.0f;
                    t.woodDelivered += c.carryAmount;
                    c.carryAmount = 0;
                    if (t.woodDelivered >= t.woodNeeded) {
                        t.materialsDone = true;
                        t.buildTimer = 0.0f;
                    } else {
                        c.state = JobState::BuildFetch; // fetch more
                        c.path.clear();
                    }
                }
            } else {
                // final on-site construction; AutoBuilder.update spawns the Building
                t.buildTimer += dt;
            }
            break;
        }
        default:
            c.state = JobState::BuildFetch;
            break;
        }
        return; // builders don't run the harvester FSM
    }

    // ---- harvester / loiter FSM ----
    switch (c.state) {
    case JobState::Idle: {
        if (c.assignedBuilding >= 0 && c.assignedBuilding < (int)buildings.size()) {
            const auto& b = buildings[c.assignedBuilding];
            if (!b.complete || !isHarvester(b.type)) { c.assignedBuilding = -1; break; }
            tryFindResource(c, world, b);
        }
        break;
    }
    case JobState::GoToResource: {
        if (c.targetResTile >= 0) {
            int tx = c.targetResTile % MAP_W, ty = c.targetResTile / MAP_W;
            if (!isResourceTile(world.getTile(tx, ty)) || world.getRes(tx, ty) <= 0) {
                c.targetResTile = -1; c.path.clear(); c.state = JobState::Idle; break;
            }
        }
        if (c.path.empty()) {
            if (c.targetResTile >= 0) { c.state = JobState::Harvesting; c.timer = 0.0f; }
            else c.state = JobState::Idle;
        } else walkPath(c, dt);
        break;
    }
    case JobState::Harvesting: {
        if (c.targetResTile < 0) { c.state = JobState::Idle; break; }
        int tx = c.targetResTile % MAP_W, ty = c.targetResTile / MAP_W;
        TileType t = world.getTile(tx, ty);
        if (!isResourceTile(t) || world.getRes(tx, ty) <= 0) {
            c.targetResTile = -1;
            if (c.carryAmount > 0) tryFindStore(c, world, buildings);
            else c.state = JobState::Idle;
            break;
        }
        c.timer += dt;
        if (c.timer >= HARVEST_TIME) {
            c.timer = 0.0f;
            int16_t amt = world.getRes(tx, ty);
            amt = (int16_t)(amt - 1);
            world.setRes(tx, ty, amt);
            c.carrying = (t == TileType::StoneDeposit) ? ResourceType::Stone : ResourceType::Wood;
            c.carryAmount++;
            if (amt <= 0) {
                world.convertDepleted(tx, ty,
                    (t == TileType::StoneDeposit) ? TileType::Dirt : TileType::Grass);
                c.targetResTile = -1;
            }
            if (c.carryAmount >= CARRY_CAPACITY || c.targetResTile < 0) {
                if (c.carryAmount > 0) tryFindStore(c, world, buildings);
                else c.state = JobState::Idle;
            }
        }
        break;
    }
    case JobState::GoToStore: {
        if (c.path.empty()) c.state = JobState::Depositing;
        else walkPath(c, dt);
        break;
    }
    case JobState::Depositing: {
        if (c.carryAmount > 0) { econ.add(c.carrying, c.carryAmount); c.carryAmount = 0; }
        c.state = JobState::Idle;
        break;
    }
    case JobState::Loitering: {
        c.timer -= dt;
        Vector2 tgt{ c.loiterTargetX, c.loiterTargetY };
        if (c.timer <= 0.0f) {
            TileCoord cur = citizenTile(c);
            int ox = cur.x, oy = cur.y;
            float ang = (float)(rand() % 1000) * 0.006283f;
            int rad = 2 + (rand() % 4);
            int nx = ox + (int)(cosf(ang) * rad);
            int ny = oy + (int)(sinf(ang) * rad);
            if (!world.isWalkable(nx, ny)) { nx = ox; ny = oy; }
            tgt = worldCenterOf(nx, ny);
            c.loiterTargetX = tgt.x; c.loiterTargetY = tgt.y;
            c.timer = 1.5f + (float)(rand() % 100) / 100.0f;
        }
        moveTo(c.pos, tgt, CITIZEN_SPEED * 0.5f, dt);
        c.state = JobState::Idle; // eligible for build/harvest re-assignment
        break;
    }
    default: break;
    }
}

// walk along path; returns true when the path is fully consumed (arrived)
// (defined near walkPath above)

bool spawnCitizen(std::vector<Citizen>& citizens, const World& world,
                  const std::vector<Building>& buildings)
{
    int idx = nearestStorehouse(buildings, worldCenterOf(world.origin));
    Vector2 at = worldCenterOf(world.origin);
    if (idx >= 0) at = { (float)(buildings[idx].tx + 1) * TILE_SIZE, (float)(buildings[idx].ty + 1) * TILE_SIZE };
    Citizen c;
    float a = (float)(rand() % 1000) * 0.006283f;
    c.pos = { at.x + cosf(a)*TILE_SIZE, at.y + sinf(a)*TILE_SIZE };
    c.state = JobState::Idle;
    citizens.push_back(c);
    return true;
}

void drawCitizen(const Citizen& c, Texture2D atlas) {
    const int cw = TextureGen::citizenSpriteW();
    const int ch = TextureGen::citizenSpriteH();
    if (atlas.id == 0) {
        DrawCircleV(c.pos, TILE_SIZE*0.25f, c.carryAmount > 0 ? YELLOW : TextureGen::Pal::Citizen);
        return;
    }
    Rectangle src = TextureGen::srcCitizen();
    float scale = 1.1f;
    float dw = cw * scale, dh = ch * scale;
    Rectangle dst{ c.pos.x - dw * 0.5f, c.pos.y - dh * 0.5f, dw, dh };
    Vector2 origin{ 0, 0 };
    // builders read as a distinct tint so you can spot them hauling
    Color tint = WHITE;
    if (c.buildTaskId >= 0) tint = Color{ 180, 220, 255, 255 };
    else if (c.carryAmount > 0) tint = (c.carrying == ResourceType::Wood)
                                       ? Color{ 255, 230, 150, 255 }
                                       : Color{ 230, 230, 245, 255 };
    DrawTexturePro(atlas, src, dst, origin, 0.0f, tint);
}
