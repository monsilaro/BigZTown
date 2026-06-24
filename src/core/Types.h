#pragma once
// Types.h — small shared value types and helpers.

#include <cstdint>
#include "core/Config.h"
#include "raylib.h"

struct TileCoord {
    int16_t x = 0;
    int16_t y = 0;

    bool operator==(const TileCoord& o) const { return x == o.x && y == o.y; }
    bool operator!=(const TileCoord& o) const { return !(*this == o); }
};

// flat index helpers (row-major). inBounds checked by caller.
inline int tileIndex(int x, int y) { return y * MAP_W + x; }

// world (pixel) center of a tile
inline Vector2 worldCenterOf(int tx, int ty) {
    return { (tx + 0.5f) * TILE_SIZE, (ty + 0.5f) * TILE_SIZE };
}
inline Vector2 worldCenterOf(TileCoord c) {
    return worldCenterOf((int)c.x, (int)c.y);
}

// pixel position -> tile
inline TileCoord tileAtWorld(float wx, float wy) {
    return { (int16_t)(wx / TILE_SIZE), (int16_t)(wy / TILE_SIZE) };
}

enum class ResourceType : uint8_t { Wood = 0, Stone, Count };
