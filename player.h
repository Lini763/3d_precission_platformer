#pragma once

#include "raylib.h"
#include <vector>

struct GameCamera;

struct Player {
    Vector3 pos{};
    float radius = 30.0f;
    float moveSpeed = 400.0f;
    float velocityY = 0.0f;
    Color color = { 255, 0, 0, 255 };

    float velX = 0.0f;
    float velZ = 0.0f;
    float accel = 45000.0f;
    float slideRate = 64.0f;
    float maxSpeed = 400.0f * 600.0f;

    float equipment = 0.0f;
    float coins = 0.0f;
    bool inquicksand = false;
    float quicksandjump = 30.0f;
    std::vector<float> gravity{ 1800.0f, 0.0f }; // [0] = accel, [1] = jerk
};

void InitPlayer(Player& player, Camera3D& camera, Vector3& cameraOffset);
void InitPlayer(Player& player, GameCamera& gameCamera);

void UpdatePlayer(Player& player, Camera3D& camera, Vector3& cameraOffset, float rotateSpeed, float dt);
void UpdatePlayer(Player& player, GameCamera& gameCamera, float dt);

void DrawPlayer(const Player& player);
void RespawnPlayer(Player& player);