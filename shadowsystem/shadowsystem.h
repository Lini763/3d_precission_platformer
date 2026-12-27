#pragma once

#include "levelsystem/level.h"
#include "player/player.h"

struct ShadowData {
    float x = 0.0f;
    float y = 0.2f;
    float z = 0.0f;
    float radius = 30.0f;
};

ShadowData ComputePlayerShadow(const Player& player, const Level& level);
void DrawPlayerShadow(const ShadowData& shadow);