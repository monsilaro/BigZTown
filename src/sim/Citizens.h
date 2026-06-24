#pragma once
// Citizens.h — entity + FSM + movement + job assignment.

#include <vector>
#include <cstdint>
#include "raylib.h"
#include "core/Types.h"
#include "sim/Buildings.h"
#include "sim/Economy.h"
#include "world/World.h"

struct AutoBuilder;

enum class JobState : uint8_t {
    Idle = 0,
    GoToResource,
    Harvesting,
    GoToStore,
    Depositing,
    Loitering,        // unemployed, wandering near origin
    BuildFetch,       // haul wood from storehouse to construction site
    BuildToSite,
    BuildConstruct
};

struct Citizen {
    Vector2 pos{};
    JobState state = JobState::Idle;
    int assignedBuilding = -1;   // index into buildings, -1 = unemployed
    int buildTaskId = -1;        // stable id into AutoBuilder tasks, -1 = none
    ResourceType carrying = ResourceType::Wood;
    int carryAmount = 0;
    std::vector<TileCoord> path;
    int targetResTile = -1;      // flat index of resource tile being worked
    float timer = 0.0f;          // harvest / delivery timer
    float loiterTargetX = 0.0f, loiterTargetY = 0.0f;
};

// seed START_CITIZENS citizens at the world origin
void seedCitizens(std::vector<Citizen>& citizens, const World& world);

// offer idle citizens to pending build tasks (takes priority over harvesting)
void assignBuildJobs(std::vector<Citizen>& citizens, AutoBuilder& autoBuilder);

// assign remaining idle unemployed citizens to nearest harvester with open slots
void assignJobs(std::vector<Citizen>& citizens, std::vector<Building>& buildings);

// advance one citizen's FSM by dt
void updateCitizen(Citizen& c, float dt, World& world,
                   const std::vector<Building>& buildings, Economy& econ,
                   AutoBuilder& autoBuilder);

// spawn a new citizen at a completed storehouse (population growth)
bool spawnCitizen(std::vector<Citizen>& citizens, const World& world,
                  const std::vector<Building>& buildings);

// draw a citizen
void drawCitizen(const Citizen& c, Texture2D atlas);
