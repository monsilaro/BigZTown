#include "world/World.h"
#include "FastNoiseLite.h"
#include <cmath>

void World::generate(int seed) {
    const size_t n = static_cast<size_t>(MAP_W) * MAP_H;
    tiles.resize(n);
    resAmount.resize(n, 0);
    occupied.assign(n, false);

    FastNoiseLite elev, forest, stone;
    elev.SetSeed(seed);
    elev.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    elev.SetFrequency(ELEV_FREQ);

    forest.SetSeed(seed + 1);
    forest.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    forest.SetFrequency(FOREST_FREQ);

    stone.SetSeed(seed + 2);
    stone.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    stone.SetFrequency(STONE_FREQ);

    for (int y = 0; y < MAP_H; ++y) {
        for (int x = 0; x < MAP_W; ++x) {
            const int idx = tileIndex(x, y);
            const float e = elev.GetNoise((float)x, (float)y);

            if (e < WATER_LEVEL) {
                tiles[idx] = static_cast<uint8_t>(TileType::Water);
                resAmount[idx] = 0;
                continue;
            }

            const float f = forest.GetNoise((float)x, (float)y);
            const float s = stone.GetNoise((float)x, (float)y);

            if (f > FOREST_THRESH) {
                tiles[idx] = static_cast<uint8_t>(TileType::Forest);
                resAmount[idx] = static_cast<int16_t>(FOREST_WOOD);
            } else if (s > STONE_THRESH) {
                tiles[idx] = static_cast<uint8_t>(TileType::StoneDeposit);
                resAmount[idx] = static_cast<int16_t>(STONE_AMOUNT);
            } else {
                tiles[idx] = static_cast<uint8_t>(TileType::Grass);
                resAmount[idx] = 0;
            }
        }
    }

    // pick town origin near map center: nearest walkable Grass tile
    const int cx = MAP_W / 2;
    const int cy = MAP_H / 2;
    TileCoord best{-1, -1};
    int bestD = INT32_MAX;
    const int R = 32;
    for (int dy = -R; dy <= R; ++dy) {
        for (int dx = -R; dx <= R; ++dx) {
            const int x = cx + dx;
            const int y = cy + dy;
            if (!inBounds(x, y)) continue;
            if (getTile(x, y) == TileType::Grass) {
                int d = dx * dx + dy * dy;
                if (d < bestD) { bestD = d; best = { (int16_t)x, (int16_t)y }; }
            }
        }
    }
    if (best.x < 0) {
        // fallback: scan whole map
        for (int y = 0; y < MAP_H && best.x < 0; ++y)
            for (int x = 0; x < MAP_W && best.x < 0; ++x)
                if (getTile(x, y) == TileType::Grass)
                    best = { (int16_t)x, (int16_t)y };
    }
    origin = best;
}
