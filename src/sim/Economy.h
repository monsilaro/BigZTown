#pragma once
// Economy.h — global stockpile (phase 1 is global).

#include "core/Types.h"
#include "core/Config.h"

struct Economy {
    int wood = START_WOOD;
    int stone = START_STONE;

    bool canAfford(int w, int s) const { return wood >= w && stone >= s; }
    void spend(int w, int s) { wood -= w; stone -= s; }
    void add(ResourceType r, int amount) {
        if (r == ResourceType::Wood)  wood  += amount;
        else if (r == ResourceType::Stone) stone += amount;
    }
};
