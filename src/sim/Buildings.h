#pragma once
// Buildings.h — building types, placement, footprint occupancy.

#include <cstdint>
#include "core/Types.h"

enum class BuildingType : uint8_t { Storehouse = 0, Woodcutter, Quarry, House, Count };

struct Building {
    BuildingType type = BuildingType::Storehouse;
    int tx = 0;            // top-left tile of footprint
    int ty = 0;
    int w = 2;             // footprint in tiles
    int h = 2;
    ResourceType harvests = ResourceType::Wood; // Woodcutter->Wood, Quarry->Stone
    int workers = 0;       // currently assigned citizens
    bool complete = false; // false while under construction (non-functional)
};

// footprint cost helpers (wood only in phase 1)
inline void buildingCost(BuildingType t, int& outWood, int& outStone) {
    switch (t) {
        case BuildingType::Storehouse: outWood = 50; outStone = 0;  break;
        case BuildingType::Woodcutter: outWood = 30; outStone = 0;  break;
        case BuildingType::Quarry:     outWood = 40; outStone = 0;  break;
        case BuildingType::House:      outWood = HOUSE_COST_WOOD; outStone = 0; break;
        default: outWood = 0; outStone = 0; break;
    }
}

inline int buildingTypeIndex(BuildingType t) { return static_cast<int>(t); }
inline int buildingTypeCount() { return static_cast<int>(BuildingType::Count); }

inline bool isHarvester(BuildingType t) {
    return t == BuildingType::Woodcutter || t == BuildingType::Quarry;
}

inline ResourceType harvestedBy(BuildingType t) {
    return (t == BuildingType::Quarry) ? ResourceType::Stone : ResourceType::Wood;
}

// Returns true if the footprint at (tx,ty) can be placed: fully in-bounds, all
// underlying tiles walkable terrain, none occupied.
bool canPlaceFootprint(const struct World& w, int tx, int ty, int fw, int fh);

// Place the building: mark footprint occupied. Assumes canPlaceFootprint true.
void placeFootprint(struct World& w, int tx, int ty, int fw, int fh);

// Release footprint occupancy (when a planned build is cancelled / not used).
void releaseFootprint(struct World& w, int tx, int ty, int fw, int fh);

// Build a flat-index list of the footprint tiles for a building.
void footprintIndices(const Building& b, int outIndices[], int& outCount);

// Find a valid 2x2 footprint near (nearX,nearY), scanning outward in rings.
// If requireResourceType >= 0 (0=Wood/Forest,1=Stone/StoneDeposit), the chosen
// footprint must be within ZONING_RADIUS of a tile of that resource type.
// Returns true and sets outTx/outTy on success.
bool findValidFootprintNear(const struct World& w, int nearX, int nearY,
                            int requireResourceType, int maxRadius,
                            int& outTx, int& outTy);
