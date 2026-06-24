#pragma once
// AutoBuilder.h — the settlement AI that auto-grows the village.
//
// Buildings are no longer placed by the player. The AutoBuilder enqueues
// BuildTasks; citizens (builders) physically haul wood from a Storehouse to the
// construction site and erect the building over time. When materials + final
// construction are done, a completed Building is spawned.

#include <vector>
#include "sim/Buildings.h"

struct World;
struct Economy;

enum class Policy : uint8_t { Balanced = 0, Wood, Stone, Housing, Count };

struct BuildTask {
    int id = 0;                     // stable id (citizens reference tasks by id)
    BuildingType type = BuildingType::Storehouse;
    int tx = 0, ty = 0;             // reserved footprint top-left (w=h=2)
    int woodNeeded = 0;
    int woodDelivered = 0;
    int assignedBuilder = -1;       // citizen index, -1 if none
    float buildTimer = 0.0f;        // final on-site construction timer
    bool  materialsDone = false;    // all wood delivered
};

struct AutoBuilder {
    std::vector<BuildTask> tasks;
    float decisionTimer = 0.0f;
    Policy policy = Policy::Balanced;
    int nextTaskId = 1;

    // Place the free starting buildings (1 Storehouse + 1 Woodcutter, complete).
    void bootstrap(World& world, std::vector<Building>& buildings);

    // Per-frame: decision tick (enqueue) + completion (spawn Building, drop task).
    void update(float dt, World& world, std::vector<Building>& buildings,
                Economy& econ, int pop, int capacity);

    // Look up a task by stable id (nullptr if missing/completed).
    BuildTask* findTaskById(int id);

    // Assign an idle citizen (by index) to an unassigned task. Returns task id
    // or -1 if none available.
    int claimTask(int citizenIndex);

    // Number of tasks still needing a builder.
    int unassignedCount() const;
};

inline const char* policyName(Policy p) {
    switch (p) {
        case Policy::Balanced: return "Balanced";
        case Policy::Wood:     return "Wood";
        case Policy::Stone:    return "Stone";
        case Policy::Housing:  return "Housing";
        default:               return "?";
    }
}

// Population capacity derived from completed buildings.
int computeCapacity(const std::vector<Building>& buildings);
