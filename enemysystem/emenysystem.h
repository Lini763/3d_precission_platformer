#pragma once

#include "raylib.h"
#include "levelsystem/level.h"
#include "player/player.h"
#include <vector>

enum class EnemyType {
    Chaser,
    Jumper
};

struct Enemy {
    Vector3 pos{ 0.0f, 0.0f, 0.0f };
    Vector3 vel{ 0.0f, 0.0f, 0.0f };
    float radius = 20.0f;
    float moveSpeed = 220.0f;
    float jumpSpeed = 650.0f;
    float hp = 100.0f;
    Color color{ 150, 0, 75, 255 };
    EnemyType type = EnemyType::Chaser;
    bool alive = true;
};

void InitEnemies(std::vector<Enemy>& enemies);
void SpawnEnemy(std::vector<Enemy>& enemies, Vector3 pos, EnemyType type = EnemyType::Chaser);
void SpawnEnemiesFromLevel(std::vector<Enemy>& enemies, const Level& level, EnemyType defaultType = EnemyType::Chaser);
void ReloadEnemies(std::vector<Enemy>& enemies, const Level& level, EnemyType defaultType = EnemyType::Chaser);
void UpdateEnemies(std::vector<Enemy>& enemies, const Player& player, const Level& level, float dt);
void DrawEnemies(const std::vector<Enemy>& enemies);