#pragma once

#include "raylib.h"

struct Player;

struct GameCamera {
    Camera3D camera{};
    Vector3 offset{};
    float rotateSpeed = 0.03f;
};

GameCamera InitGameCamera(const Vector3& targetPos, Vector3& offset, float rotateSpeed);
void UpdateGameCamera(GameCamera& gameCamera, const Player& player, float dt);