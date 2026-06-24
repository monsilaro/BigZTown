#pragma once
// Config.h — all tunable constants live here (phase 1).

#include <cstdint>

// ---- window / map ----
constexpr int   TILE_SIZE     = 24;       // pixels per tile (top-down)
constexpr int   MAP_W         = 128;
constexpr int   MAP_H         = 128;
constexpr int   SCREEN_W      = 1280;
constexpr int   SCREEN_H      = 720;
constexpr int   WORLD_SEED    = 2026;

// ---- terrain generation ----
constexpr float ELEV_FREQ     = 0.02f;
constexpr float WATER_LEVEL   = -0.25f;   // GetNoise below this -> water
constexpr float FOREST_FREQ   = 0.06f;
constexpr float FOREST_THRESH = 0.35f;
constexpr float STONE_FREQ    = 0.08f;
constexpr float STONE_THRESH  = 0.60f;

// ---- resources ----
constexpr int   FOREST_WOOD   = 20;       // wood in one forest tile
constexpr int   STONE_AMOUNT  = 30;
constexpr int   START_WOOD    = 100;
constexpr int   START_STONE   = 0;
constexpr int   START_CITIZENS = 4;

// ---- citizen behaviour ----
constexpr float CITIZEN_SPEED  = 3.0f;    // tiles / second
constexpr float HARVEST_TIME   = 1.5f;    // seconds per harvest action
constexpr int   CARRY_CAPACITY = 5;       // units carried before returning
constexpr int   WORKER_SLOTS   = 2;       // workers per harvester building

// ---- camera ----
constexpr float ZOOM_MIN = 0.4f;
constexpr float ZOOM_MAX = 3.0f;
constexpr float PAN_SPEED = 600.0f;       // screen pixels / second at zoom=1

// ---- resource search radius (how far a worker scans for resource tiles) ----
constexpr int   RESOURCE_SEARCH_RADIUS = 40; // tiles from the worker's building

// movement snap epsilon in pixels
constexpr float MOVE_EPSILON = 1.5f;

// how often (seconds) a citizen re-plans if it has no path
constexpr float REPLAN_INTERVAL = 0.5f;

// ---- auto-builder / village growth ----
constexpr float BUILD_INTERVAL       = 7.0f;   // AutoBuilder decision tick
constexpr float DELIVER_TIME         = 1.0f;   // on-site time per material delivery
constexpr float BUILD_FINAL_TIME     = 2.0f;   // final on-site construction after materials
constexpr int   HOUSE_COST_WOOD      = 25;     // wood to deliver to build a House
constexpr int   BASE_CAPACITY        = START_CITIZENS; // pop cap with no houses
constexpr int   HOUSE_CAPACITY       = 4;      // citizens per completed House
constexpr float CITIZEN_SPAWN_INTERVAL = 10.0f; // pop growth tick (if capacity free)
constexpr int   ZONING_RADIUS        = 12;     // harvester footprint must be within this of its resource
constexpr int   MAX_PENDING_BUILDS   = 2;      // max concurrent BuildTasks queued
