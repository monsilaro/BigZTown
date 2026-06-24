#pragma once
// TextureGen.h — procedural art. No image files; everything is generated in
// code on the CPU and uploaded once.
//
// Art direction: "Nordique froid" palette + exact per-pixel recipes from the
// project's art handoff (README.md). Value-only jitter, coherent world-space
// value-noise so adjacent terrain tiles blend.

#include "raylib.h"
#include "world/Tiles.h"

struct World; // fwd

enum class BuildingType : uint8_t; // defined in Buildings.h

namespace TextureGen {

// Nordique froid palette (RGB).
namespace Pal {
    inline constexpr Color Water      {  34,  70, 116, 255 };
    inline constexpr Color Grass      {  82, 126,  98, 255 };
    inline constexpr Color Dirt       { 104,  98,  88, 255 };
    inline constexpr Color Canopy     {  40,  88,  74, 255 };
    inline constexpr Color Trunk      {  70,  60,  54, 255 };
    inline constexpr Color Rock       { 112, 120, 134, 255 };
    inline constexpr Color RockEdge   {  78,  86, 100, 255 };
    inline constexpr Color Storehouse {  98,  92,  84, 255 };
    inline constexpr Color Woodcutter { 116,  86,  72, 255 };
    inline constexpr Color Quarry     { 106, 114, 126, 255 };
    inline constexpr Color House      { 126,  82,  76, 255 };
    inline constexpr Color Citizen    { 240, 150,  40, 255 };
}

// UI chrome colours (interface-only, constant across palettes).
namespace UI {
    inline constexpr Color Panel      {  14,  17,  20, 224 }; // ~0.88 alpha
    inline constexpr Color Border     {  44,  51,  59, 255 }; // #2C333B
    inline constexpr Color Accent     { 111, 169,  75, 255 }; // #6FA94B
    inline constexpr Color AccentInk  {  14,  16,  19, 255 }; // #0E1013
    inline constexpr Color Text       { 231, 235, 238, 255 }; // #E7EBEE
    inline constexpr Color TextDim    { 139, 148, 158, 255 };
}

// Full-map terrain texture (world-continuous). Must be called AFTER InitWindow.
Texture2D bakeTerrain(const World& world);

// Small sprite atlas: 4 buildings (48x48) + citizen (14x18).
Texture2D bakeAtlas();

// Repaint a single tile's 24x24 region in the terrain texture (after a tile
// change, e.g. depletion). No-op if the texture id is 0.
void repaintTile(Texture2D& terrain, const World& world, int tileIdx);

// Upload any pending terrain repaints to the GPU (call once per frame after the
// sim tick). Batches all dirty tiles into one upload.
void flushTerrain(Texture2D& terrain);

// Free the CPU-side terrain image buffer.
void unloadTerrain();

// sprite source rectangles (atlas coords)
Rectangle srcBuilding(int buildingTypeIndex); // 0..2 -> 48x48 cells
Rectangle srcCitizen();                       // 14x18

inline int   buildingSpriteSize() { return 2 * TILE_SIZE; } // 48
inline int   citizenSpriteW()     { return 14; }
inline int   citizenSpriteH()     { return 18; }

void unload(Texture2D& tex);

} // namespace TextureGen
