# AGENTS.md

## Build & run

```bash
cmake -B build && cmake --build build --config Release
```

Binary: `build/Release/game.exe` (Windows/MSVC) or `build/game` (macOS/Linux).

- When rebuilding **fails with `LNK1104: cannot open game.exe`**, the previous run is still open — kill the `game` process first (`Stop-Process -Name game` on Windows) before rebuilding.
- raylib 5.5 is fetched via CMake FetchContent (first configure needs network). The only vendored header is `external/FastNoiseLite.h` — **do not add other asset/image files**; all art is generated in code.
- Dev machine in the spec is macOS/Apple Clang, but this checkout builds on **Windows with MSVC 2022** (`cmake -G "Visual Studio 17 2022" -A x64`). Both work; CMakeLists is toolchain-agnostic.
- New `.cpp` files must be added to the `add_executable(game ...)` list in `CMakeLists.txt` (there is no globbing).

## Toolchain / conventions

- C++20, `/permissive- /Zc:__cplusplus` on MSVC. raylib's C types (`Vector2`, `Color`, `Rectangle`) are used directly — do not wrap them.
- **Includes are path-qualified relative to `src/`** (e.g. `#include "sim/Buildings.h"`, `#include "core/Config.h"`). The only include root added to the target is `src` + `external`. Do not add per-subdir include dirs; always qualify.
- `external/FastNoiseLite.h` is included as `#include "FastNoiseLite.h"` (flat, from `external/`).
- No test suite. Verify by building + a short smoke run (`game.exe` should launch and not exit).

## Architecture (what's not obvious from filenames)

- **`src/sim/` is the simulation; `src/render/` is presentation; `src/world/` is the shared grid; `src/core/` is leaf utilities.** `sim` depends on `world`/`render`/`core`; `render` depends on `world`/`sim`; there is no cycle.
- The terrain is a **single map-sized `Texture2D`** (`MAP_W*TILE_SIZE` square, ~37 MB) baked once with world-continuous value-noise, drawn as one quad. It is NOT a per-tile atlas — this is required so adjacent tiles blend. The CPU `Image` is retained in `TextureGen.cpp` for live repainting.
- **Tile depletion flow**: `World::convertDepleted()` marks the tile dirty; `main.cpp` calls `TextureGen::repaintTile()` for each `world.dirtyTiles` entry, then `TextureGen::flushTerrain()` does one batched GPU upload per frame. Do not call `UpdateTexture` directly.
- Buildings under construction are `complete == false` (non-functional: not a valid job site, no capacity, not a deposit target). The AutoBuilder reserves footprints (via `placeFootprint`/`occupied`) at plan time so they don't overlap.
- **`BuildTask`s are referenced by stable `id`, not vector index** (the vector erases on completion). Citizens store `buildTaskId`; look up via `AutoBuilder::findTaskById()`.
- A* is the headline C++ piece: flat-indexed scratch buffers + binary heap, reused across calls. Called many times per tick — keep it allocation-light.

## Auto-village specifics (current design)

- No manual building placement. Bootstrap is free: 1 Storehouse + 1 Woodcutter at the town origin (`AutoBuilder::bootstrap`).
- Builders (tinted blue) haul wood Storehouse → site → construct. Harvester loop: resource → Storehouse → global economy. Population grows when `capacity > pop` (`capacity = BASE_CAPACITY + houses*HOUSE_CAPACITY`).
- **All tunables live in `src/core/Config.h`** — tune pacing, costs, radii, intervals there, not scattered in source.
- Policy (`Balanced/Wood/Stone/Housing`) is the player's only real lever; keys `1/2/3`=speed, `Space`=pause, `B`=cycle policy.

## Design references (do not edit as code)

- `docs/SPEC.md` — Phase-1 gameplay/architecture spec.
- `docs/ART.md` — art direction: the **Nordique froid** palette and exact per-pixel texture recipes. `TextureGen.cpp` must follow these recipes/RGBs; do not improvise colors.
- `docs/Planche Reference Visuelle.dc.html` — interactive visual reference (opens in a browser, loads `docs/support.js`). Reference only, not shipped.
