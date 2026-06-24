#include "sim/AutoBuilder.h"
#include "world/World.h"
#include "sim/Economy.h"
#include "core/Config.h"
#include "world/Tiles.h"
#include <algorithm>

// ---- capacity ----
int computeCapacity(const std::vector<Building>& buildings) {
    int cap = BASE_CAPACITY;
    for (const auto& b : buildings)
        if (b.complete && b.type == BuildingType::House) cap += HOUSE_CAPACITY;
    return cap;
}

// ---- village centroid (for compact growth) ----
static TileCoord villageCenter(const World& world, const std::vector<Building>& buildings) {
    if (buildings.empty()) return world.origin;
    float sx = 0, sy = 0; int n = 0;
    for (const auto& b : buildings) {
        sx += b.tx + b.w * 0.5f;
        sy += b.ty + b.h * 0.5f;
        ++n;
    }
    return { (int16_t)(sx / n), (int16_t)(sy / n) };
}

static int countComplete(const std::vector<Building>& buildings, BuildingType t) {
    int c = 0;
    for (const auto& b : buildings) if (b.complete && b.type == t) ++c;
    return c;
}

static int openHarvesterSlots(const std::vector<Building>& buildings) {
    int open = 0;
    for (const auto& b : buildings)
        if (b.complete && isHarvester(b.type))
            open += (WORKER_SLOTS - b.workers);
    return open;
}

static int assignedWorkers(const std::vector<Building>& buildings) {
    int s = 0;
    for (const auto& b : buildings) if (b.complete && isHarvester(b.type)) s += b.workers;
    return s;
}

void AutoBuilder::bootstrap(World& world, std::vector<Building>& buildings) {
    // free starting Storehouse at the town origin
    int stx = world.origin.x, sty = world.origin.y;
    if (!canPlaceFootprint(world, stx, sty, 2, 2)) {
        if (!findValidFootprintNear(world, world.origin.x, world.origin.y, -1, 16, stx, sty))
            return; // give up (very unlikely)
    }
    {
        Building b; b.type = BuildingType::Storehouse; b.tx = stx; b.ty = sty;
        b.w = 2; b.h = 2; b.complete = true;
        placeFootprint(world, stx, sty, 2, 2);
        buildings.push_back(b);
    }
    // free starting Woodcutter near a forest, if one fits
    int wtx, wty;
    if (findValidFootprintNear(world, world.origin.x, world.origin.y, 0 /*forest*/, 24, wtx, wty)) {
        Building b; b.type = BuildingType::Woodcutter; b.tx = wtx; b.ty = wty;
        b.w = 2; b.h = 2; b.complete = true; b.harvests = ResourceType::Wood;
        placeFootprint(world, wtx, wty, 2, 2);
        buildings.push_back(b);
    }
}

// Decide what to build next, or BuildingType::Count (none).
static BuildingType decideBuild(const std::vector<Building>& buildings,
                                const Economy& econ, int pop, int capacity, Policy policy)
{
    const int storehouses = countComplete(buildings, BuildingType::Storehouse);
    const int woodcutters = countComplete(buildings, BuildingType::Woodcutter);
    const int quarries     = countComplete(buildings, BuildingType::Quarry);
    const int houses       = countComplete(buildings, BuildingType::House);
    const int open         = openHarvesterSlots(buildings);
    const int assigned     = assignedWorkers(buildings);
    const int unemployed   = std::max(0, pop - assigned);

    // 1) must have a storehouse (fallback)
    if (storehouses == 0) return BuildingType::Storehouse;

    // 2) housing: pop at/near capacity
    const int houseTrigger = (policy == Policy::Housing) ? (capacity - 1) : capacity;
    if (pop >= houseTrigger && woodcutters > 0) return BuildingType::House;

    // 3) harvester when citizens have nowhere to work
    if (unemployed > 0 && open == 0) {
        if (woodcutters == 0) return BuildingType::Woodcutter;
        if (policy == Policy::Stone && quarries == 0) return BuildingType::Quarry;
        if (policy == Policy::Wood)  return BuildingType::Woodcutter;
        // balanced: build a quarry once wood income is established, else woodcutter
        if (quarries == 0 && econ.wood > 60) return BuildingType::Quarry;
        return BuildingType::Woodcutter;
    }

    // 4) policy-driven extra production even if not strictly needed
    if (policy == Policy::Wood && open == 0)   return BuildingType::Woodcutter;
    if (policy == Policy::Stone && open == 0)  return BuildingType::Quarry;
    if (policy == Policy::Housing)             return BuildingType::House;

    // 5) secondary storehouse as the village spreads
    if ((int)buildings.size() >= 8 && storehouses == 1 && econ.wood > 80)
        return BuildingType::Storehouse;

    return BuildingType::Count;
}

void AutoBuilder::update(float dt, World& world, std::vector<Building>& buildings,
                         Economy& econ, int pop, int capacity)
{
    // ---- complete finished tasks -> spawn Building ----
    for (auto it = tasks.begin(); it != tasks.end(); ) {
        BuildTask& t = *it;
        if (t.materialsDone && t.buildTimer >= BUILD_FINAL_TIME) {
            Building b;
            b.type = t.type; b.tx = t.tx; b.ty = t.ty;
            b.w = 2; b.h = 2; b.complete = true;
            if (isHarvester(t.type)) b.harvests = harvestedBy(t.type);
            buildings.push_back(b);
            it = tasks.erase(it);
        } else {
            ++it;
        }
    }

    // ---- decision tick ----
    decisionTimer += dt;
    if (decisionTimer < BUILD_INTERVAL) return;
    decisionTimer = 0.0f;

    if ((int)tasks.size() >= MAX_PENDING_BUILDS) return;

    BuildingType want = decideBuild(buildings, econ, pop, capacity, policy);
    if (want == BuildingType::Count) return;

    TileCoord center = villageCenter(world, buildings);
    int tx, ty;
    bool placed = false;
    if (want == BuildingType::Woodcutter) {
        placed = findValidFootprintNear(world, center.x, center.y, 0, 26, tx, ty);
    } else if (want == BuildingType::Quarry) {
        placed = findValidFootprintNear(world, center.x, center.y, 1, 26, tx, ty);
    } else {
        // Storehouse / House: cluster near center
        placed = findValidFootprintNear(world, center.x, center.y, -1, 18, tx, ty);
    }
    if (!placed) return;

    BuildTask t;
    t.id = nextTaskId++;
    t.type = want;
    t.tx = tx; t.ty = ty;
    int cw = 0, cs = 0; buildingCost(want, cw, cs);
    t.woodNeeded = cw;
    placeFootprint(world, tx, ty, 2, 2); // reserve footprint
    tasks.push_back(t);
}

BuildTask* AutoBuilder::findTaskById(int id) {
    if (id < 0) return nullptr;
    for (auto& t : tasks) if (t.id == id) return &t;
    return nullptr;
}

int AutoBuilder::claimTask(int citizenIndex) {
    for (auto& t : tasks) {
        if (t.assignedBuilder < 0) {
            t.assignedBuilder = citizenIndex;
            return t.id;
        }
    }
    return -1;
}

int AutoBuilder::unassignedCount() const {
    int c = 0;
    for (const auto& t : tasks) if (t.assignedBuilder < 0) ++c;
    return c;
}
