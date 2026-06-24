#pragma once
// World.h — terrain grid, generation, walkability, resource tiles.

#include <vector>
#include <cstdint>
#include "core/Config.h"
#include "world/Tiles.h"
#include "core/Types.h"

struct World {
    std::vector<uint8_t> tiles;      // TileType as uint8_t, MAP_W*MAP_H
    std::vector<int16_t> resAmount;  // parallel: remaining resource on tile
    std::vector<bool>    occupied;   // set true where a building footprint sits

    // tiles whose baked terrain pixels changed and need a texture repaint.
    std::vector<int>     dirtyTiles;

    // town origin: a walkable Grass tile near map center where citizens spawn
    TileCoord origin{};

    void generate(int seed);

    bool inBounds(int x, int y) const {
        return x >= 0 && y >= 0 && x < MAP_W && y < MAP_H;
    }

    TileType getTile(int x, int y) const {
        return static_cast<TileType>(tiles[tileIndex(x, y)]);
    }
    TileType getTile(TileCoord c) const { return getTile(c.x, c.y); }

    void setTile(int x, int y, TileType t) {
        tiles[tileIndex(x, y)] = static_cast<uint8_t>(t);
    }

    // Convert a depleted resource tile to its exhausted form (Grass/Dirt) and
    // mark it dirty so the baked terrain texture can be repainted.
    void convertDepleted(int x, int y, TileType exhaustedType) {
        setTile(x, y, exhaustedType);
        resAmount[tileIndex(x, y)] = 0;
        dirtyTiles.push_back(tileIndex(x, y));
    }

    // walkable: in-bounds + walkable terrain + not occupied by a building
    bool isWalkable(int x, int y) const {
        if (!inBounds(x, y)) return false;
        if (occupied[tileIndex(x, y)]) return false;
        return isWalkableTile(getTile(x, y));
    }
    bool isWalkable(TileCoord c) const { return isWalkable(c.x, c.y); }

    int16_t getRes(int idx) const { return resAmount[idx]; }
    int16_t getRes(int x, int y) const { return resAmount[tileIndex(x, y)]; }
    void    setRes(int x, int y, int16_t v) { resAmount[tileIndex(x, y)] = v; }

    void setOccupied(int x, int y, bool v) { occupied[tileIndex(x, y)] = v; }
};
