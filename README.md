# bigztown — auto-village city builder (C++20 / raylib 5.5)

A top-down, procedurally-rendered colony builder where the **village grows
itself**. There is no manual placement: an AutoBuilder enqueues construction
tasks, and **citizen agents A\*-pathfind** to haul wood from a storehouse to
each construction site and erect it. Every texture is generated in code at boot
(no asset files) using the **Nordique froid** palette.

The headline is the **agent simulation** — you watch a living village expand.

## Build

```
cmake -B build && cmake --build build --config Release
```
Run: `./build/Release/game.exe` (Windows) or `./build/game` (macOS/Linux).

raylib 5.5 is fetched via CMake FetchContent (no manual setup). The only
vendored header is `external/FastNoiseLite.h`.

## Controls

| Key | Action |
|---|---|
| `WASD` / arrows | pan camera |
| mouse wheel | zoom (toward cursor) |
| `Space` | pause |
| `1` / `2` / `3` | sim speed 1× / 2× / 4× |
| `B` | cycle build policy (Balanced / Wood / Stone / Housing) |

## How it works

- **Bootstrap**: a free Storehouse + Woodcutter are placed at the town origin.
- **Harvesters** (Woodcutter / Quarry) A\* to the nearest resource tile, harvest
  until full, carry it back to a Storehouse, deposit → global stockpile rises.
- **AutoBuilder** periodically decides the next build (driven by unemployment,
  resource deficits, pop-vs-capacity, and the active policy) and reserves a
  footprint near the relevant zone (forest / stone / village center).
- **Builders** (tinted blue) haul wood from a Storehouse to the construction
  site; when enough is delivered + a short on-site phase elapses, the building
  completes and becomes functional.
- **Houses** raise the population capacity → new citizens spawn → more workers
  → the loop accelerates.
- Resource tiles deplete and turn back to grass/dirt (repainted live).

## Project structure

```
src/
├── main.cpp              window, sim tick, render glue, HUD, input
├── core/                 Config (all tunables), Types, Camera2D helper
├── world/                Tiles enum + predicates, World grid + generation
├── sim/                  Buildings, Citizens (FSM), Economy, AutoBuilder, A* Pathfind
└── render/               TextureGen (procedural atlas + map-sized terrain texture)
docs/                     SPEC.md (gameplay spec), ART.md (art handoff), visual reference
```

## Design docs

- `docs/SPEC.md` — Phase-1 gameplay & architecture spec.
- `docs/ART.md` — art direction (Nordique froid palette + per-pixel recipes).
- `docs/Planche Reference Visuelle.dc.html` — interactive visual reference (open
  in a browser; loads `docs/support.js`).
