#pragma once
// Pathfind.h — A* on the grid.

#include <vector>
#include "core/Types.h"

struct World; // fwd

// Returns a tile path from start to goal (excluding start, including goal),
// or empty if unreachable. 4-directional, uniform cost.
std::vector<TileCoord> findPath(const World& w, TileCoord start, TileCoord goal);

// Find the nearest walkable neighbour (4-conn) of a *target* tile to (tx,ty).
// Returns {-1,-1} if none walkable. `out` also gets the path from `from` to
// that neighbour, or empty if none reachable.
// Scans resource tiles of the matching type within a radius and A* to the
// nearest reachable adjacent walkable tile. Returns true if found.
bool findNearestResourceTarget(
    const World& w,
    TileCoord from,
    int matchResourceType, // 0 = Wood (Forest), 1 = Stone (StoneDeposit)
    int radiusTiles,
    TileCoord& outTargetTile,   // the resource tile itself
    TileCoord& outStandTile,    // walkable neighbour to stand on
    std::vector<TileCoord>& outPath);

// Find nearest walkable neighbour of an arbitrary tile (e.g. a building's
// footprint) reachable from `from`. Returns true on success.
bool findNearestAdjacentReachable(
    const World& w,
    TileCoord from,
    int footprintTiles[], int footprintCount, // flat indices of footprint tiles
    TileCoord& outStandTile,
    std::vector<TileCoord>& outPath);
