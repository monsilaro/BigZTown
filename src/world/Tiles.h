#pragma once
// Tiles.h — terrain tile enum + predicates.

#include <cstdint>
#include "core/Config.h"

enum class TileType : uint8_t {
    Water = 0,
    Grass,
    Dirt,
    Forest,
    StoneDeposit,
    Count
};

inline constexpr int TileTypeCount() { return static_cast<int>(TileType::Count); }

// Walkable (citizens can stand / pass): Grass, Dirt.
inline bool isWalkableTile(TileType t) {
    return t == TileType::Grass || t == TileType::Dirt;
}

// Tiles that carry harvestable resources.
inline bool isResourceTile(TileType t) {
    return t == TileType::Forest || t == TileType::StoneDeposit;
}
