# Handoff — City Builder · Phase 1 · Art Direction & Look

## Overview
This package locks the **visual look** of a top-down, procedurally-rendered C++/raylib
city/colony builder (Phase 1). It nails down the exact color palettes, the per-pixel
procedural recipes for every texture, the building/citizen sprites, and the HUD — so the
in-engine art reads clearly and feels cohesive.

The headline of the game is the **agent simulation** (A\* pathfinding citizens), but this
handoff is specifically about **how it should look**: every texture is baked in code at boot
(no asset files), and this document gives you the precise numbers to reproduce.

**Chosen palette to ship: `Nordique froid`** (cool blue-greens). The other two palettes
(`Verts naturels`, `Ocre chaud`) are documented as alternates — keep them as a `Palette`
struct if you want runtime theme switching, otherwise hardcode Nordique froid.

## About the design files
The file `Planche Reference Visuelle.dc.html` is a **design reference rendered in HTML +
`<canvas>`** — it draws the real procedural art with JavaScript so you can see the target
look and read exact RGB values. **It is not production code to ship.** The actual deliverable
is **C++20 / raylib 5.5** following `SPEC.md` (the full Phase-1 spec). Translate the texture
recipes below into `TextureGen.cpp` and the constants into `Config.h`.

To view the reference: open the `.dc.html` in a browser (it loads `support.js` from the same
folder). Use the Tweaks panel to switch palette / re-seed the scene / toggle the tile grid.

## Fidelity
**High-fidelity.** Colors and recipes are final. Reproduce the procedural textures with the
exact base RGBs, frequencies, and amplitudes listed here. Pixel art is intentionally chunky
(24 px tiles, nearest-neighbor, no smoothing).

---

## The procedural texture system

All textures are baked once at boot into a single atlas `Texture2D` via raylib's Image API
(CPU pixels → `LoadTextureFromImage`), then drawn from `srcRect`s. No image files.

### Coherent value-noise (the backbone of the look)
Every texture uses a **deterministic value-noise** sampled in *world-pixel* coordinates so
adjacent tiles blend. Use `FastNoiseLite` with `SetNoiseType(NoiseType_Value)` (remap its
`[-1,1]` output to `[0,1]`), or a tiny hash-lattice value-noise. The reference uses the
hash-lattice form below (translate directly to C++):

```
hash(x,y,s)  -> float in [0,1]   // integer-lattice hash, e.g. mix of large primes
vnoise(x,y,s):                    // bilinear smoothstep interpolation of 4 lattice hashes
    xi=floor(x), yi=floor(y); xf=x-xi, yf=y-yi
    u = xf*xf*(3-2*xf);  v = yf*yf*(3-2*yf)
    a=hash(xi,yi,s); b=hash(xi+1,yi,s); c=hash(xi,yi+1,s); d=hash(xi+1,yi+1,s)
    return a*(1-u)*(1-v) + b*u*(1-v) + c*(1-u)*v + d*u*v
```
`s` is an integer noise channel (use a different `s` per feature so they don't correlate).

> **Golden rule:** jitter the **value** (luminosity) only — add the same delta to R, G *and* B.
> Never jitter hue per pixel (it scintillates). Keep all jitter low-frequency.

### Per-tile pixel recipes (24×24 each)
`px,py` = world pixel coords. `lx = px mod 24`, `ly = py mod 24` (in-tile). `clamp` to 0–255.

**Common base+jitter helper** (used by grass / dirt, and as the substrate for forest/stone):
```
n  = vnoise(px*0.13, py*0.13, 11);  j = (n-0.5)*2*AMP      // AMP=14 for grass/dirt
r=base.r+j; g=base.g+j; b=base.b+j
sp = vnoise(px*0.85, py*0.85, 7)
if sp < 0.07:  r-=22; g-=22; b-=12      // dark speckle
elif sp > 0.94: r+=12; g+=16; b+=8      // light speckle
```

**Water** (no tile features — continuous):
```
base = palette.water
n = vnoise(px*0.15, py*0.15, 11); j=(n-0.5)*2*10;  r=base.r+j; g=base.g+j; b=base.b+j
rip = vnoise(px*0.22, py*0.16, 5)
if rip > 0.72:  r+=22; g+=30; b+=34     // bright ripple highlight
```

**Grass** — base+jitter helper with `base = palette.grass`, `AMP=14`.
**Dirt**  — base+jitter helper with `base = palette.dirt`,  `AMP=14`.

**Forest** (drawn OVER the grass substrate):
```
start from grass base+jitter (palette.grass, AMP=14)
cx = 12 + (hash(tileX,tileY,3)-0.5)*3
cy = 11 + (hash(tileX,tileY,4)-0.5)*3
edge = (vnoise(px*0.5, py*0.5, 3)-0.5)*3
dist = hypot(lx-cx, ly-cy);  rad = 8 + edge
if dist < rad:
    cn = vnoise(px*0.3, py*0.3, 9); cj=(cn-0.5)*2*12
    r=palette.canopy.r+cj; g=palette.canopy.g+cj; b=palette.canopy.b+cj
    if dist > rad-2:  r-=16; g-=18; b-=16          // darkened canopy edge
    elif cn > 0.7:    r+=12; g+=20; b+=10          // sunlit highlight
// trunk
if lx in {11,12} and ly in [floor(cy)+5 .. floor(cy)+9]:  r,g,b = palette.trunk
```

**Stone deposit** (drawn OVER the grass substrate):
```
start from grass base+jitter (palette.grass, AMP=14)
cx = 12 + (hash(tileX,tileY,13)-0.5)*2
cy = 12 + (hash(tileX,tileY,14)-0.5)*2
edge = (vnoise(px*0.6, py*0.6, 15)-0.5)*4
dist = hypot(lx-cx, ly-cy);  rad = 7 + edge
if dist < rad:
    rn = vnoise(px*0.4, py*0.4, 17); rj=(rn-0.5)*2*14
    r=palette.rock.r+rj; g=palette.rock.g+rj; b=palette.rock.b+rj
    if dist > rad-2:  r,g,b = palette.rockEdge       // dark rocky rim
    elif rn > 0.75:   r+=22; g+=22; b+=24            // bright facet
```

### Building sprites (2×2 footprint = 48×48 px, top-down roof)
Derive shading from the roof base:
```
base   = palette.{store | wood | quarry}
ridge  = base + (42, 36, 30)
border = base - (34, 26, 18)
```
Body (the roof), for x in [6..42], y in [5..43]:
```
n = vnoise(x*0.35, y*0.35, SEED); j=(n-0.5)*2*7
pitch = (y < 24) ? +10 : -9            // pitched-roof shading, lighter up-slope
set(x,y, base + j + pitch)
```
- **Ridge line:** row 23 = `ridge`; row 24 = `ridge - 12`.
- **Border:** 1 px outline (top row 5, bottom row 42, left col 6, right col 42) = `border`.
- **Drop shadow:** x in [8..43], y in [44..46] = black at alpha 0.30.

**Accents (what makes each building readable at a glance):**
- **Storehouse** — loading bay: cols 18–30, rows 33–41 = tan `(200,170,118)`; frame `(120,96,60)`
  on its left/right/top edges; vertical divider at col 24 = `(150,124,84)`.
- **Woodcutter** — forestry marker: cols 33–40, rows 7–13 = `palette.canopy + (18,26,8)` with a
  dark frame `palette.canopy - (22,38,16)`; a log pile rows 38 & 40, cols 14–23 in warm browns
  (`palette.trunk + (46,28,10)` and `+ (60,40,18)`).
- **Quarry** — stone pile: cols 28–39, rows 32–41 = `palette.rock ± vnoise*30`; frame on
  left/top = `palette.rockEdge`.

### Citizen sprite (~14×18 px, must POP)
Drawn as stacked rects; a dark silhouette behind gives the liseré:
```
outline = (28,24,30)   skin = (240,200,150)   legs = (48,48,64)
body    = palette.citizen        // saturated, OUT of the terrain palette
1) outline silhouette: head rect, torso rect, two leg rects (drawn first, slightly larger)
2) head fill = skin; torso fill = body; arms (1px columns) = body; legs = legs
3) right-side body shade: black @ alpha 0.18 over a few px
```
Citizen world size ≈ half a tile; draw centered on the agent position.

---

## Palettes (base RGB)

> Ship **Nordique froid**. Keep all three if you want a runtime theme toggle.

| Role        | **Nordique froid** (ship) | Verts naturels (alt) | Ocre chaud (alt) |
|-------------|---------------------------|----------------------|------------------|
| Water       | `34, 70, 116`             | `40, 90, 140`        | `44, 116, 126`   |
| Grass       | `82, 126, 98`             | `90, 140, 60`        | `140, 150, 74`   |
| Dirt        | `104, 98, 88`             | `122, 92, 60`        | `154, 112, 66`   |
| Forest canopy | `40, 88, 74`            | `40, 92, 40`         | `86, 108, 48`    |
| Forest trunk  | `70, 60, 54`            | `74, 52, 36`         | `88, 60, 34`     |
| Stone rock  | `112, 120, 134`           | `122, 122, 130`      | `156, 144, 118`  |
| Stone edge  | `78, 86, 100`             | `88, 88, 100`        | `116, 102, 80`   |
| Storehouse  | `98, 92, 84`              | `112, 82, 52`        | `128, 94, 54`    |
| Woodcutter  | `116, 86, 72`             | `142, 72, 50`        | `152, 88, 48`    |
| Quarry      | `106, 114, 126`           | `112, 112, 120`      | `144, 130, 110`  |
| **Citizen** | `240, 150, 40` (amber)    | `230, 90, 50` (orange)| `30, 165, 200` (cyan) |

The citizen color is deliberately the most saturated thing on screen and **outside** the
terrain hue family, so the eye tracks agents. Nordique uses warm amber to pop on cool greens.

### Nordique froid as C++ (drop-in)
```cpp
// Color = raylib RGBA. Alpha 255 unless noted.
namespace Pal {  // Nordique froid
    constexpr Color Water       = {  34,  70, 116, 255 };
    constexpr Color Grass       = {  82, 126,  98, 255 };
    constexpr Color Dirt        = { 104,  98,  88, 255 };
    constexpr Color Canopy      = {  40,  88,  74, 255 };
    constexpr Color Trunk       = {  70,  60,  54, 255 };
    constexpr Color Rock        = { 112, 120, 134, 255 };
    constexpr Color RockEdge    = {  78,  86, 100, 255 };
    constexpr Color Storehouse  = {  98,  92,  84, 255 };
    constexpr Color Woodcutter  = { 116,  86,  72, 255 };
    constexpr Color Quarry      = { 106, 114, 126, 255 };
    constexpr Color Citizen     = { 240, 150,  40, 255 };
}
```

---

## HUD
Top bar, full width. Semi-opaque dark panel `rgba(14,17,20,0.88)`, 1 px border
`#2C333B`, mono font, strong contrast over the terrain.

- **Left cluster** — three stats, 26 px gap: each is a 14×14 swatch + label + bold value.
  - `WOOD` — swatch = `palette.woodcutter`
  - `STONE` — swatch = `palette.rock`
  - `CITIZENS` — swatch = `palette.citizen`
- **Right cluster** — `BUILD` label + a pill showing the current selection
  (e.g. `Woodcutter · [2]`), pill bg = UI green `#6FA94B`, text near-black `#0E1013`.
- **Build hotkeys** legend: `1 Storehouse`, `2 Woodcutter`, `3 Quarry`, `Esc/0 sortir`.

(The HUD chrome — panel/border/green accent — is UI, not procedural terrain art. The green
`#6FA94B` and mono type are interface-only choices; keep them constant across palettes.)

---

## Config.h constants (from SPEC.md, art-relevant)
```cpp
constexpr int   TILE_SIZE   = 24;
constexpr float WATER_LEVEL = -0.25f;   // GetNoise below this -> Water
constexpr float ELEV_FREQ   = 0.02f;
constexpr float FOREST_FREQ = 0.06f;  constexpr float FOREST_THRESH = 0.35f;
constexpr float STONE_FREQ  = 0.08f;  constexpr float STONE_THRESH  = 0.60f;
```
Note: `*_FREQ`/`*_THRESH` drive **terrain placement** (which tile goes where) via FastNoiseLite.
The texture-recipe frequencies above (0.13, 0.15, 0.3 …) are separate — they drive the
**per-pixel look** of each tile and are independent of the macro terrain noise.

---

## Reference rendering rules (match these in-engine)
- 24 px tiles, **nearest-neighbor** scaling (`SetTextureFilter(..., TEXTURE_FILTER_POINT)`),
  no smoothing — pixels stay crisp at any zoom.
- Bake everything into **one atlas**, draw from `srcRect`s so quads batch.
- Only draw the **visible tile rectangle** (+1 margin) per frame — never iterate all
  `MAP_W*MAP_H` tiles. (See SPEC.md acceptance criteria.)
- Tonal hierarchy: terrain = mid/desaturated values → buildings = medium contrast →
  citizens = max saturation. This creates depth without isometric projection.

## Files in this bundle
- `Planche Reference Visuelle.dc.html` — the interactive visual reference (open in a browser).
- `support.js` — runtime the reference HTML needs (same folder).
- `SPEC.md` — the full Phase-1 gameplay/architecture spec (build system, World, A\*, Citizens,
  Buildings, Economy, acceptance criteria). The art recipes above feed `TextureGen.cpp`.

## What to build
Implement Phase 1 per `SPEC.md` in C++20 / raylib 5.5. For `TextureGen.cpp`, reproduce the
recipes above with the **Nordique froid** palette. Everything else (World gen, A\*, Citizen
FSM, Buildings, Economy, Camera, HUD) follows `SPEC.md`.
