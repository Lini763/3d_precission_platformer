#pragma once

#include "level.h"
#include "player.h"

void ApplySurfaceProperties(Player& player, float tileType);
void RespawnPlayer(Player& player, const Level& level);
void ApplyEquipmentLiftPhysics(Player& player, const Level& level, float dt);