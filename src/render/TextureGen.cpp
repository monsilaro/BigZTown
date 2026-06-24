#include "render/TextureGen.h"
#include "sim/Buildings.h"
#include "world/World.h"
#include "core/Config.h"
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace TextureGen {

// ---- integer-lattice hash -> [0,1] ----
static inline float hash2(int x, int y, int s) {
    uint32_t h = (uint32_t)x * 374761393u;
    h ^= (uint32_t)y * 668265263u;
    h ^= (uint32_t)s * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h >> 8) * (1.0f / 0x00FFFFFFu); // [0,1]
}

// bilinear smoothstep value-noise
static inline float vnoise(float x, float y, int s) {
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float xf = x - xi, yf = y - yi;
    float u = xf * xf * (3.0f - 2.0f * xf);
    float v = yf * yf * (3.0f - 2.0f * yf);
    float a = hash2(xi,     yi,     s);
    float b = hash2(xi + 1, yi,     s);
    float c = hash2(xi,     yi + 1, s);
    float d = hash2(xi + 1, yi + 1, s);
    return a*(1-u)*(1-v) + b*u*(1-v) + c*(1-u)*v + d*u*v;
}

static inline uint8_t clamp8(int v) { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); }

struct RGB { int r, g, b; };
static inline Color toColor(const RGB& c, int a = 255) {
    return { clamp8(c.r), clamp8(c.g), clamp8(c.b), (uint8_t)a };
}
static inline RGB operator+(const RGB& a, const RGB& b) { return { a.r+b.r, a.g+b.g, a.b+b.b }; }
static inline RGB operator-(const RGB& a, const RGB& b) { return { a.r-b.r, a.g-b.g, a.b-b.b }; }
static inline RGB operator+(const RGB& a, int j)        { return { a.r+j, a.g+j, a.b+j }; }

static inline RGB C(const Color& c) { return { c.r, c.g, c.b }; }

// ============================================================
// TERRAIN — per-world-pixel recipes into a raw RGBA buffer.
// px,py = world pixel coords. lx,ly = in-tile local coords.
// ============================================================

static inline void writePx(Color* buf, int W, int x, int y, const RGB& c, int a = 255) {
    buf[y * W + x] = toColor(c, a);
}

// grass/dirt base+jitter helper (writes into a 24x24 region at origin ox,oy)
static inline void grassDirtSubstrate(Color* buf, int W, int ox, int oy,
                                       int worldPx0, int worldPy0, const RGB& base, int amp)
{
    for (int ly = 0; ly < TILE_SIZE; ++ly) {
        for (int lx = 0; lx < TILE_SIZE; ++lx) {
            const int px = worldPx0 + lx;
            const int py = worldPy0 + ly;
            float n = vnoise(px * 0.13f, py * 0.13f, 11);
            int j = (int)((n - 0.5f) * 2.0f * amp);
            RGB c = base + j;
            float sp = vnoise(px * 0.85f, py * 0.85f, 7);
            if (sp < 0.07f)        c = c - RGB{22, 22, 12};
            else if (sp > 0.94f)   c = c + RGB{12, 16, 8};
            writePx(buf, W, ox + lx, oy + ly, c);
        }
    }
}

// paint one tile (tx,ty) into buf (W = full terrain width)
static void paintTile(Color* buf, int W, const World& world, int tx, int ty) {
    const int ox = tx * TILE_SIZE;
    const int oy = ty * TILE_SIZE;
    const int wpx = tx * TILE_SIZE; // world-pixel origin of this tile
    const int wpy = ty * TILE_SIZE;
    const TileType t = world.getTile(tx, ty);

    if (t == TileType::Water) {
        const RGB base = C(Pal::Water);
        for (int ly = 0; ly < TILE_SIZE; ++ly) {
            for (int lx = 0; lx < TILE_SIZE; ++lx) {
                const int px = wpx + lx, py = wpy + ly;
                float n = vnoise(px * 0.15f, py * 0.15f, 11);
                int j = (int)((n - 0.5f) * 2.0f * 10.0f);
                RGB c = base + j;
                float rip = vnoise(px * 0.22f, py * 0.16f, 5);
                if (rip > 0.72f) c = c + RGB{22, 30, 34};
                writePx(buf, W, ox + lx, oy + ly, c);
            }
        }
        return;
    }

    // grass substrate for Grass / Dirt / Forest / StoneDeposit
    RGB sub = (t == TileType::Dirt) ? C(Pal::Dirt) : C(Pal::Grass);
    grassDirtSubstrate(buf, W, ox, oy, wpx, wpy, sub, 14);

    if (t == TileType::Forest) {
        const float fcx = 12.0f + (hash2(tx, ty, 3) - 0.5f) * 3.0f;
        const float fcy = 11.0f + (hash2(tx, ty, 4) - 0.5f) * 3.0f;
        const RGB canopy = C(Pal::Canopy);
        const RGB trunk  = C(Pal::Trunk);
        for (int ly = 0; ly < TILE_SIZE; ++ly) {
            for (int lx = 0; lx < TILE_SIZE; ++lx) {
                const int px = wpx + lx, py = wpy + ly;
                float edge = (vnoise(px * 0.5f, py * 0.5f, 3) - 0.5f) * 3.0f;
                float dist = sqrtf((lx - fcx) * (lx - fcx) + (ly - fcy) * (ly - fcy));
                float rad = 8.0f + edge;
                if (dist < rad) {
                    float cn = vnoise(px * 0.3f, py * 0.3f, 9);
                    int cj = (int)((cn - 0.5f) * 2.0f * 12.0f);
                    RGB c = canopy + cj;
                    if (dist > rad - 2.0f)      c = c - RGB{16, 18, 16};
                    else if (cn > 0.70f)        c = c + RGB{12, 20, 10};
                    writePx(buf, W, ox + lx, oy + ly, c);
                }
                // trunk
                int tcy = (int)floorf(fcy);
                if ((lx == 11 || lx == 12) && ly >= tcy + 5 && ly <= tcy + 9)
                    writePx(buf, W, ox + lx, oy + ly, trunk);
            }
        }
        return;
    }

    if (t == TileType::StoneDeposit) {
        const float scx = 12.0f + (hash2(tx, ty, 13) - 0.5f) * 2.0f;
        const float scy = 12.0f + (hash2(tx, ty, 14) - 0.5f) * 2.0f;
        const RGB rock = C(Pal::Rock);
        const RGB redge = C(Pal::RockEdge);
        for (int ly = 0; ly < TILE_SIZE; ++ly) {
            for (int lx = 0; lx < TILE_SIZE; ++lx) {
                const int px = wpx + lx, py = wpy + ly;
                float edge = (vnoise(px * 0.6f, py * 0.6f, 15) - 0.5f) * 4.0f;
                float dist = sqrtf((lx - scx) * (lx - scx) + (ly - scy) * (ly - scy));
                float rad = 7.0f + edge;
                if (dist < rad) {
                    float rn = vnoise(px * 0.4f, py * 0.4f, 17);
                    int rj = (int)((rn - 0.5f) * 2.0f * 14.0f);
                    RGB c = rock + rj;
                    if (dist > rad - 2.0f)      c = redge;
                    else if (rn > 0.75f)        c = c + RGB{22, 22, 24};
                    writePx(buf, W, ox + lx, oy + ly, c);
                }
            }
        }
        return;
    }
    // Grass / Dirt: substrate only, already painted.
}

static Image newTerrainImage(const World& world) {
    const int W = MAP_W * TILE_SIZE;
    const int H = MAP_H * TILE_SIZE;
    Image img = GenImageColor(W, H, BLACK);
    Color* buf = (Color*)img.data;
    for (int ty = 0; ty < MAP_H; ++ty)
        for (int tx = 0; tx < MAP_W; ++tx)
            paintTile(buf, W, world, tx, ty);
    return img;
}

// Held in RAM so depletion repaints are cheap; flushed to GPU once per dirty
// frame via flushTerrain().
static Image   g_terrainImg = {0};
static bool    g_terrainDirty = false;

Texture2D bakeTerrain(const World& world) {
    g_terrainImg = newTerrainImage(world);
    g_terrainDirty = false;
    Texture2D tex = LoadTextureFromImage(g_terrainImg);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    return tex;
}

void repaintTile(Texture2D& /*terrain*/, const World& world, int tileIdx) {
    if (g_terrainImg.data == nullptr) return;
    const int W = MAP_W * TILE_SIZE;
    const int tx = tileIdx % MAP_W;
    const int ty = tileIdx / MAP_W;
    Color* buf = (Color*)g_terrainImg.data;
    paintTile(buf, W, world, tx, ty); // writes this tile's 24x24 region in place
    g_terrainDirty = true;
}

void flushTerrain(Texture2D& terrain) {
    if (g_terrainDirty && g_terrainImg.data != nullptr && terrain.id != 0) {
        UpdateTexture(terrain, g_terrainImg.data);
        g_terrainDirty = false;
    }
}

void unloadTerrain() {
    if (g_terrainImg.data != nullptr) {
        UnloadImage(g_terrainImg);
        g_terrainImg = {0};
    }
    g_terrainDirty = false;
}

// ============================================================
// BUILDINGS (48x48, pitched roof + accents) and CITIZEN (14x18)
// ============================================================

namespace {
    // fill a rect in an Image (local sprite coords)
    void fillRect(Image& img, int x0, int y0, int x1, int y1, Color c) {
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x)
                ImageDrawPixel(&img, x, y, c);
    }
    void putPx(Image& img, int x, int y, Color c) { ImageDrawPixel(&img, x, y, c); }

    void bakeBuilding(Image& img, int ox, int oy, const RGB& base, int seed,
                      BuildingType type)
    {
        const RGB ridge  = base + RGB{42, 36, 30};
        const RGB border = base - RGB{34, 26, 18};
        // body (pitched roof)
        for (int y = 5; y <= 43; ++y) {
            for (int x = 6; x <= 42; ++x) {
                float n = vnoise(x * 0.35f, y * 0.35f, seed);
                int j = (int)((n - 0.5f) * 2.0f * 7.0f);
                int pitch = (y < 24) ? 10 : -9;
                RGB c = base + (j + pitch);
                putPx(img, ox + x, oy + y, toColor(c));
            }
        }
        // ridge line
        for (int x = 6; x <= 42; ++x) {
            putPx(img, ox + x, oy + 23, toColor(ridge));
            putPx(img, ox + x, oy + 24, toColor(ridge - RGB{12,12,12}));
        }
        // border outline
        for (int x = 6; x <= 42; ++x) { putPx(img, ox + x, oy + 5,  toColor(border));
                                        putPx(img, ox + x, oy + 42, toColor(border)); }
        for (int y = 5; y <= 43; ++y) { putPx(img, ox + 6,  oy + y, toColor(border));
                                        putPx(img, ox + 42, oy + y, toColor(border)); }
        // drop shadow
        Color shadow{0,0,0,76}; // alpha 0.30
        for (int y = 44; y <= 46; ++y)
            for (int x = 8; x <= 43; ++x)
                putPx(img, ox + x, oy + y, shadow);

        // accents
        if (type == BuildingType::Storehouse) {
            RGB tan{200,170,118}, frame{120,96,60}, div{150,124,84};
            fillRect(img, ox+18, oy+33, ox+30, oy+41, toColor(tan));
            // frame left/right/top
            for (int y = 33; y <= 41; ++y) { putPx(img, ox+18, oy+y, toColor(frame));
                                             putPx(img, ox+30, oy+y, toColor(frame)); }
            for (int x = 18; x <= 30; ++x) putPx(img, ox+x, oy+33, toColor(frame));
            for (int y = 33; y <= 41; ++y) putPx(img, ox+24, oy+y, toColor(div));
        } else if (type == BuildingType::Woodcutter) {
            RGB marker = C(Pal::Canopy) + RGB{18,26,8};
            RGB mframe = C(Pal::Canopy) - RGB{22,38,16};
            fillRect(img, ox+33, oy+7, ox+40, oy+13, toColor(marker));
            for (int y = 7; y <= 13; ++y) { putPx(img, ox+33, oy+y, toColor(mframe));
                                            putPx(img, ox+40, oy+y, toColor(mframe)); }
            for (int x = 33; x <= 40; ++x) putPx(img, ox+x, oy+7, toColor(mframe));
            // log pile, rows 38 & 40, cols 14-23
            RGB log1 = C(Pal::Trunk) + RGB{46,28,10};
            RGB log2 = C(Pal::Trunk) + RGB{60,40,18};
            for (int x = 14; x <= 23; ++x) { putPx(img, ox+x, oy+38, toColor(log1));
                                             putPx(img, ox+x, oy+40, toColor(log2)); }
        } else if (type == BuildingType::Quarry) {
            RGB rock = C(Pal::Rock), redge = C(Pal::RockEdge);
            for (int y = 32; y <= 41; ++y)
                for (int x = 28; x <= 39; ++x) {
                    float rn = vnoise(x*0.5f, y*0.5f, 21);
                    int rj = (int)((rn-0.5f)*2.0f*30.0f);
                    RGB c = rock + rj;
                    putPx(img, ox+x, oy+y, toColor(c));
                }
            for (int y = 32; y <= 41; ++y) putPx(img, ox+28, oy+y, toColor(redge));
            for (int x = 28; x <= 39; ++x) putPx(img, ox+x, oy+32, toColor(redge));
        } else if (type == BuildingType::House) {
            // door (dark) bottom-center, lit window (warm glow)
            RGB door = base - RGB{60, 50, 40};
            fillRect(img, ox+21, oy+33, ox+26, oy+42, toColor(door));
            RGB window{232, 200, 110};
            fillRect(img, ox+30, oy+20, ox+35, oy+26, toColor(window));
            putPx(img, ox+32, oy+23, toColor(door)); // mullion
        }
    }

    void bakeCitizen(Image& img, int ox, int oy) {
        const RGB outline{28,24,30}, skin{240,200,150}, legs{48,48,64}, body = C(Pal::Citizen);
        // clear cell to transparent first
        for (int y = 0; y < 18; ++y)
            for (int x = 0; x < 14; ++x)
                putPx(img, ox+x, oy+y, BLANK);
        // 1) outline silhouette (slightly larger rects)
        fillRect(img, ox+3, oy+0, ox+10, oy+6, toColor(outline));   // head outline
        fillRect(img, ox+2, oy+5, ox+11, oy+12, toColor(outline));  // torso outline
        fillRect(img, ox+3, oy+12, ox+6, oy+18, toColor(outline));  // leg L outline
        fillRect(img, ox+7, oy+12, ox+10, oy+18, toColor(outline)); // leg R outline
        // 2) fills
        fillRect(img, ox+4, oy+1, ox+9, oy+5, toColor(skin));       // head
        fillRect(img, ox+3, oy+6, ox+10, oy+12, toColor(body));     // torso
        putPx(img, ox+2, oy+7, toColor(body)); putPx(img, ox+11, oy+7, toColor(body)); // arms
        putPx(img, ox+2, oy+8, toColor(body)); putPx(img, ox+11, oy+8, toColor(body));
        fillRect(img, ox+4, oy+13, ox+5, oy+17, toColor(legs));     // leg L
        fillRect(img, ox+8, oy+13, ox+9, oy+17, toColor(legs));     // leg R
        // 3) right-side shade
        Color shade{0,0,0,46}; // alpha ~0.18
        for (int y = 6; y <= 11; ++y) putPx(img, ox+10, oy+y, shade);
        for (int y = 6; y <= 11; ++y) putPx(img, ox+9, oy+y, shade);
    }
}

Texture2D bakeAtlas() {
    const int W = 4 * 48 + 14;     // 4 buildings + citizen
    const int H = 48;
    Image img = GenImageColor(W, H, BLANK);

    bakeBuilding(img, 0,    0, C(Pal::Storehouse), 31, BuildingType::Storehouse);
    bakeBuilding(img, 48,   0, C(Pal::Woodcutter), 32, BuildingType::Woodcutter);
    bakeBuilding(img, 96,   0, C(Pal::Quarry),     33, BuildingType::Quarry);
    bakeBuilding(img, 144,  0, C(Pal::House),      34, BuildingType::House);
    bakeCitizen(img, 192, 0);

    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

Rectangle srcBuilding(int idx) { return { (float)(idx * 48), 0.0f, 48.0f, 48.0f }; }
Rectangle srcCitizen()         { return { 192.0f, 0.0f, 14.0f, 18.0f }; }

void unload(Texture2D& tex) {
    if (tex.id != 0) UnloadTexture(tex);
    tex = {};
}

} // namespace TextureGen
