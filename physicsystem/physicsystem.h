#pragma once

struct Level;
struct Player;

void ApplySurfaceProperties(Player& player, float tileType);
void RespawnPlayer(Player& player, const Level& level);
void ApplyEquipmentLiftPhysics(Player& player, const Level& level, float dt);