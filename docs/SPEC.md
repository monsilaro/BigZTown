# SPEC — City Builder, Phase 1 (C++ / raylib)

## Objective
Build a **playable** top-down city/colony builder in **modern C++ (C++20)** where the city
feels *alive*: a noise-generated terrain, **procedurally generated art** (every texture baked
in code — no asset files), buildings you place with the mouse, and **citizen agents that
pathfind (A\*) to work, harvest resources, and carry them back to a storehouse** on a
continuous simulation tick.

The headline is the **agent simulation**, not the rendering. Prioritize clean, idiomatic C++
(value semantics, flat arrays, a tidy entity + FSM design, a modular A\*) and a correct build
over feature count.

> Visual look (palettes + texture recipes) is fully specified in `README.md`. Ship the
> **Nordique froid** palette.

## Tech stack (do not substitute)
- **raylib 5.5** — windowing, Camera2D (pan/zoom), Image/Texture API, input. CMake FetchContent.
- **FastNoiseLite** — single-header noise, vendored at `external/FastNoiseLite.h`
  (raw: https://raw.githubusercontent.com/Auburn/FastNoiseLite/master/Cpp/FastNoiseLite.h).
- **CMake ≥ 3.16**, C++20, Apple Clang (dev machine is macOS).

## Non-goals (explicitly OUT of phase 1 — do NOT build)
- Isometric projection (phase 1 is top-down orthographic; iso is a phase-2 visual swap)
- Population growth, food, citizen needs/happiness, day-night
- Per-storehouse inventories / logistics routing (phase 1 uses one global stockpile)
- Resource regrowth, save/load, roads, terrain editing
- Fixed-timestep determinism (phase 1 is dt-based)

Design the structures so these slot in later, but **do not implement them now.**

---

## Project structure
```
city-builder/
├── CMakeLists.txt
├── external/
│   └── FastNoiseLite.h
└── src/
    ├── main.cpp          // window, sim tick, render, glue
    ├── Config.h          // all tunable constants
    ├── Types.h           // TileCoord, small helpers
    ├── Tiles.h           // TileType enum + properties
    ├── World.h / .cpp    // terrain grid, generation, walkability, resource tiles
    ├── TextureGen.h/.cpp // procedural atlas baking (terrain, buildings, citizen)
    ├── Pathfind.h / .cpp // A* on the grid -> std::vector<TileCoord>
    ├── Buildings.h / .cpp// building types, placement, footprint occupancy
    ├── Citizens.h / .cpp // entity + FSM + movement + job assignment
    ├── Economy.h         // global stockpile (wood, stone) + build costs
    └── Camera.h          // Camera2D pan/zoom helper (header-only ok)
```

---

## CMakeLists.txt
```cmake
cmake_minimum_required(VERSION 3.16)
project(city_builder CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
  raylib
  GIT_REPOSITORY https://github.com/raysan5/raylib.git
  GIT_TAG 5.5
)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(raylib)

add_executable(game
  src/main.cpp
  src/World.cpp
  src/TextureGen.cpp
  src/Pathfind.cpp
  src/Buildings.cpp
  src/Citizens.cpp
)
target_include_directories(game PRIVATE external src)
target_link_libraries(game PRIVATE raylib)
```
Build from a clean checkout (must work with no manual steps beyond placing FastNoiseLite.h):
```
cmake -B build && cmake --build build && ./build/game
```

---

## Config.h — tunable constants (all in one place)
```cpp
constexpr int   TILE_SIZE   = 24;      // pixels per tile (top-down)
constexpr int   MAP_W       = 128;     // tiles
constexpr int   MAP_H       = 128;
constexpr int   SCREEN_W    = 1280;
constexpr int   SCREEN_H    = 720;
constexpr int   WORLD_SEED  = 2026;

// terrain generation
constexpr float ELEV_FREQ   = 0.02f;
constexpr float WATER_LEVEL = -0.25f;  // GetNoise below this -> water
constexpr float FOREST_FREQ = 0.06f;
constexpr float FOREST_THRESH = 0.35f; // dense-forest tiles on land
constexpr float STONE_FREQ  = 0.08f;
constexpr float STONE_THRESH = 0.60f;

// resources
constexpr int   FOREST_WOOD  = 20;     // wood in one forest tile before depletion
constexpr int   STONE_AMOUNT = 30;
constexpr int   START_WOOD   = 100;
constexpr int   START_STONE  = 0;
constexpr int   START_CITIZENS = 4;

// citizen behaviour
constexpr float CITIZEN_SPEED   = 3.0f; // tiles / second
constexpr float HARVEST_TIME    = 1.5f; // seconds per harvest action
constexpr int   CARRY_CAPACITY  = 5;    // units carried before returning
constexpr int   WORKER_SLOTS    = 2;    // workers per harvester building

// camera
constexpr float ZOOM_MIN = 0.4f, ZOOM_MAX = 3.0f, PAN_SPEED = 600.0f;
```

---

## Tiles.h — terrain
```cpp
enum class TileType : uint8_t {
    Water = 0, Grass, Dirt, Forest, StoneDeposit, Count
};
// Walkable (citizens can stand/pass): Grass, Dirt.
// Blocking: Water, Forest, StoneDeposit (you path to an ADJACENT walkable tile).
inline bool isWalkableTile(TileType t) {
    return t == TileType::Grass || t == TileType::Dirt;
}
inline bool isResourceTile(TileType t) {
    return t == TileType::Forest || t == TileType::StoneDeposit;
}
```
Resource tiles carry a remaining-amount; store a parallel `std::vector<int16_t> resAmount`
in `World` (only meaningful for Forest/StoneDeposit). When it hits 0, the tile becomes
`Grass` (or `Dirt` for stone) and stops being a target.

---

## World — grid, generation, walkability
- `std::vector<uint8_t> tiles;` size `MAP_W*MAP_H`, row-major `idx = y*MAP_W + x`.
- `std::vector<int16_t> resAmount;` parallel array for resource tiles.
- `std::vector<bool> occupied;` set true where a building footprint sits (used by walkability + placement).
- Accessors: `getTile(x,y)`, `setTile`, `inBounds`, `isWalkable(x,y)` =
  `inBounds && isWalkableTile(tile) && !occupied[idx]`.

### Generation (`World::generate(seed)`) — FastNoiseLite, `GetNoise` ≈ [-1,1]
```
elev:   OpenSimplex2, seed,   freq ELEV_FREQ
forest: OpenSimplex2, seed+1, freq FOREST_FREQ
stone:  OpenSimplex2, seed+2, freq STONE_FREQ

for each (x,y):
  e = elev.GetNoise(x,y)
  if e < WATER_LEVEL: tile = Water
  else:
    tile = Grass
    if forest.GetNoise(x,y) > FOREST_THRESH: tile = Forest; resAmount = FOREST_WOOD
    else if stone.GetNoise(x,y) > STONE_THRESH: tile = StoneDeposit; resAmount = STONE_AMOUNT
```
Pick a spawn point: scan near map center for a walkable Grass tile; that's the town origin
where starting citizens appear.

---

## TextureGen — procedural art (terrain + buildings + citizen)
> **Full pixel recipes + exact RGB are in `README.md`.** Summary: bake **one atlas Texture2D**
> at boot using the Image API on CPU, upload once. All sprites are code-generated; no files.
> Use a seeded value-noise for coherence (deterministic). Jitter value (luminosity) only.

Layout: a horizontal strip of `TILE_SIZE`-wide cells. Reserve cells for terrain (Water, Grass,
Dirt, Forest, StoneDeposit), buildings (Storehouse, Woodcutter, Quarry — 2×2 footprint baked at
`2*TILE_SIZE`), and the citizen figure.

Provide `Rectangle srcTerrain(TileType)`, `Rectangle srcBuilding(BuildingType)`,
`Rectangle srcCitizen()`. Keep the single `Texture2D` owned and unloaded on shutdown. Use
`TEXTURE_FILTER_POINT` (nearest-neighbor) so pixels stay crisp.

---

## Buildings — types, placement, costs
```cpp
enum class BuildingType : uint8_t { Storehouse, Woodcutter, Quarry, Count };

struct Building {
    BuildingType type;
    int tx, ty;            // top-left tile of footprint
    int w = 2, h = 2;      // footprint in tiles
    // harvester-only:
    ResourceType harvests; // Wood (Woodcutter) / Stone (Quarry); ignored for Storehouse
    int workers = 0;       // currently assigned citizens
};
```
- `ResourceType { Wood, Stone }`. Woodcutter→Wood, Quarry→Stone. Storehouse is the drop-off.
- **Placement**: a build-mode cursor snaps to the tile grid. The footprint must be fully
  in-bounds, on walkable terrain (no water/resource/occupied tiles under it). Valid →
  green ghost; invalid → red ghost. On left-click, if `Economy` can afford the cost, place
  it, mark `occupied` true for every footprint tile, and deduct cost.
- **Costs** (from global stockpile): Storehouse 50 wood; Woodcutter 30 wood; Quarry 40 wood.
- Keep buildings in `std::vector<Building>`.

---

## Economy.h
Global stockpile (phase 1 is global, not per-storehouse):
```cpp
struct Economy { int wood = START_WOOD; int stone = START_STONE;
    bool canAfford(int w,int s) const; void spend(int w,int s); void add(ResourceType,int); };
```
HUD shows wood + stone + citizen count + current build selection.

---

## Pathfind.cpp — A* on the grid (the core C++ piece)
```cpp
// Returns a tile path from start to goal (excluding start, including goal),
// or empty if unreachable. 4-directional, uniform cost.
std::vector<TileCoord> findPath(const World& w, TileCoord start, TileCoord goal);
```
- Nodes = walkable tiles (`World::isWalkable`). 4-neighbours (N/E/S/W) — no diagonal in
  phase 1 (avoids corner-cutting).
- Open set = priority queue keyed on `f = g + h`, `h` = Manhattan distance.
- Track `gScore` and `cameFrom` (use flat `std::vector` indexed by `y*MAP_W+x`, not a hash map).
  Reconstruct and reverse the path.
- Cap expanded nodes (e.g. MAP_W*MAP_H) and return empty on failure. Must be allocation-light
  and reusable across many citizens per tick.

Helper used by citizens: find the nearest **reachable adjacent tile** to a resource/building
(scan candidate resource tiles by distance from the worker's building, A\* to a walkable
neighbour of each, take the first that returns a non-empty path).

---

## Citizens — entity + FSM + movement
```cpp
enum class JobState : uint8_t { Idle, GoToResource, Harvesting, GoToStore, Depositing };

struct Citizen {
    Vector2 pos;                 // world pixels, smooth
    JobState state = JobState::Idle;
    int assignedBuilding = -1;   // index into buildings, -1 = unemployed
    ResourceType carrying;       // valid when carryAmount > 0
    int carryAmount = 0;
    std::vector<TileCoord> path; // current path, consumed front-to-back
    int targetResTile = -1;      // flat index of the resource tile being worked
    float timer = 0.0f;          // harvest timer
};
```
Stored in `std::vector<Citizen>`. Start `START_CITIZENS` at the town origin, `Idle`.

**Job assignment (each tick):** any `Idle`, unemployed citizen claims an open worker slot
(`workers < WORKER_SLOTS`) of the nearest harvester building; sets `assignedBuilding`,
increments that building's `workers`. Unemployed citizens with no open slots loiter near origin.

**FSM per citizen (dt-based):**
- `Idle` → if employed, find nearest matching resource tile with a reachable adjacent tile;
  set `path` via `findPath` to that neighbour, `targetResTile`, go `GoToResource`. If none, stay idle.
- `GoToResource` → walk the path (lerp `pos` toward next tile at `CITIZEN_SPEED`, pop on
  arrival). On path end, go `Harvesting`, reset `timer`.
- `Harvesting` → `timer += dt`; when `timer ≥ HARVEST_TIME`, take 1 unit: decrement the tile's
  `resAmount`, `carryAmount++`. If tile depletes → convert tile, clear `targetResTile`.
  If `carryAmount ≥ CARRY_CAPACITY` or the tile is gone → path to nearest Storehouse neighbour,
  go `GoToStore`. Else re-target another resource tile (or harvest again).
- `GoToStore` → walk path; on arrival go `Depositing`.
- `Depositing` → `Economy.add(carrying, carryAmount)`; `carryAmount = 0`; go `Idle`.

**Movement helper:** advance `pos` toward `worldCenterOf(path.front())`; when within an epsilon,
snap and `path.erase(begin())`. When `path` empties, the state's arrival branch fires.

---

## Camera.h — pan + zoom
`Camera2D`, `zoom` clamped `[ZOOM_MIN, ZOOM_MAX]` via mouse wheel (zoom toward cursor is a nice
touch). Pan with WASD / arrows at `PAN_SPEED` (scaled by 1/zoom). Clamp target to map bounds
(nice-to-have).

---

## Input / build mode
- Number keys `1/2/3` select Storehouse / Woodcutter / Quarry; `Esc` or `0` exits build mode.
- In build mode: draw a footprint ghost under the cursor (green=valid, red=invalid). Left-click
  places if valid and affordable. Right-click cancels build mode.
- Tile under cursor via `GetScreenToWorld2D(GetMousePosition(), camera)` → divide by `TILE_SIZE`.

---

## main.cpp — structure
```
InitWindow(SCREEN_W, SCREEN_H, "city-builder"); SetTargetFPS(60);
World world; world.generate(WORLD_SEED);
Texture2D atlas = TextureGen::bake();
Economy econ; std::vector<Building> buildings; std::vector<Citizen> citizens; // seed citizens
Camera2D cam = ...;

while (!WindowShouldClose()) {
    float dt = GetFrameTime();
    updateCamera(cam, dt);
    handleBuildInput(world, buildings, econ, cam);
    assignJobs(citizens, buildings);
    for (auto& c : citizens) updateCitizen(c, world, buildings, econ, dt);

    BeginDrawing();
      ClearBackground(BLACK);
      BeginMode2D(cam);
        // visible-tile culling: compute the on-screen tile rect from the camera, draw only those
        drawTerrain(world, atlas, visibleRect);
        drawBuildings(buildings, atlas);
        drawBuildGhost(...);            // build mode only
        for (auto& c : citizens) drawCitizen(c, atlas);
      EndMode2D();
      drawHUD(econ, citizens.size(), selectedBuild); DrawFPS(8, SCREEN_H-24);
    EndDrawing();
}
UnloadTexture(atlas); CloseWindow();
```
**Rendering rule:** never iterate all `MAP_W*MAP_H` tiles per frame — compute the visible tile
rectangle from the camera (+1 margin) and draw only those, all from the single atlas so quads
batch into few GPU calls.

---

## Acceptance criteria (this is "playable")
1. Clean-clone build succeeds (`cmake -B build && cmake --build build`), no steps beyond
   placing `external/FastNoiseLite.h`.
2. 1280×720 window, 60 FPS while panning/zooming a 128×128 map.
3. Terrain reads clearly: water bodies, grass, forest clusters, stone deposits — all from noise.
4. Every texture is generated in code (no image files loaded).
5. Camera pans (WASD) and zooms (wheel), clamped.
6. Build mode: select 1/2/3, see a valid/invalid ghost, place buildings; cost is deducted and
   footprint tiles become non-walkable.
7. Placing a Woodcutter assigns idle citizens, who **A\*-path** to the nearest forest, harvest
   (forest depletes and eventually turns to grass), carry wood to a Storehouse, deposit, and the
   global wood count rises. Quarry does the same for stone.
8. Citizens never walk through water, resource tiles, or buildings.
9. HUD shows wood, stone, citizen count, and the selected building. No leaked raylib resources.

---

## Phase 2 hooks (design-for, don't build)
- **Isometric renderer** — isolate all tile↔screen math behind one module so the projection
  can swap from ortho to iso (diamond tiles + row depth-sort) without touching the sim.
- **Growth loop** — add Farm→Food and Houses→capacity; citizens spawn when housed + fed.
- **Needs/happiness**, day-night, resource regrowth.
- **Per-storehouse inventory** + nearest-store routing (the deposit step already picks a store).
- **SoA citizens** + a fixed-timestep sim tick for determinism, once entity counts grow.

## Notes for the implementer
- Value types, `std::vector`/flat arrays indexed by `y*MAP_W+x`; no per-tile/per-citizen heap churn.
- Keep raylib's C `Vector2`/`Color`/`Rectangle`; don't wrap them.
- A\* must be modular and reusable — it's called many times per tick.
- All tuning lives in `Config.h`. Commit after each acceptance criterion passes.
