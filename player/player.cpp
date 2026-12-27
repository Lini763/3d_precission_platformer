#include "player/player.h"
#include "camera/camera.h"
#include <cmath>

void InitPlayer(Player& player, Camera3D& camera, Vector3& cameraOffset) {
    player.pos = { 350.0f, 1300.0f, 10.0f };
    player.radius = 30.0f;
    player.moveSpeed = 400.0f;
    player.velocityY = 0.0f;
    player.color = { 255, 0, 0, 255 };

    player.velX = 0.0f;
    player.velZ = 0.0f;
    player.accel = 45000.0f;
    player.slideRate = 64.0f;
    player.maxSpeed = player.moveSpeed * 600.0f;
    player.gravity = { 1800.0f, 0.0f };

    player.equipment = 0.0f;
    player.coins = 0.0f;
    player.inquicksand = false;
    player.quicksandjump = 30.0f;

    cameraOffset = { 300.0f, 200.0f, 300.0f };
    camera.target = player.pos;
    camera.position = {
        player.pos.x + cameraOffset.x,
        player.pos.y + cameraOffset.y,
        player.pos.z + cameraOffset.z
    };
}

void InitPlayer(Player& player, GameCamera& gameCamera) {
    InitPlayer(player, gameCamera.camera, gameCamera.offset);
}

void RespawnPlayer(Player& player) {
    player.pos = { 100.0f, 1300.0f, 100.0f };
    player.velocityY = 0.0f;
    player.velX = 0.0f;
    player.velZ = 0.0f;
}

void UpdatePlayer(Player& player, Camera3D& camera, Vector3& cameraOffset, float rotateSpeed, float dt) {
    (void)rotateSpeed;
    (void)dt;
    float forwardX = camera.target.x - camera.position.x;
    float forwardZ = camera.target.z - camera.position.z;
    float forwardLen = std::sqrt(forwardX * forwardX + forwardZ * forwardZ);
    if (forwardLen > 0.0001f) {
        forwardX /= forwardLen;
        forwardZ /= forwardLen;
    }

    if (player.quicksandjump > -50.0f) {
        player.quicksandjump -= 450.0f * dt;
        if (player.quicksandjump < -35.0f) {
            player.quicksandjump = -35.0f;
        }
    }

    const float rightX = -forwardZ;
    const float rightZ = forwardX;

    float inputX = 0.0f;
    float inputZ = 0.0f;

    if (player.inquicksand) {
        forwardX /= 5.0f;
        forwardZ /= 5.0f;
    }

    if (IsKeyDown(KEY_W)) {
        inputX += forwardX;
        inputZ += forwardZ;
    }
    if (IsKeyDown(KEY_S)) {
        inputX -= forwardX;
        inputZ -= forwardZ;
    }
    if (IsKeyDown(KEY_A)) {
        inputX -= rightX;
        inputZ -= rightZ;
    }
    if (IsKeyDown(KEY_D)) {
        inputX += rightX;
        inputZ += rightZ;
    }

    const float inputLen = std::sqrt(inputX * inputX + inputZ * inputZ);
    if (inputLen > 0.0001f) {
        inputX /= inputLen;
        inputZ /= inputLen;

        player.velX += inputX * player.accel * dt;
        player.velZ += inputZ * player.accel * dt;
        if (player.equipment == 3.0f) {
            player.velX += inputX * player.accel * dt;
            player.velZ += inputZ * player.accel * dt;
        }
    }

    const float pow2Divisor = std::pow(2.0f, player.slideRate * dt);
    if (pow2Divisor > 0.0001f) {
        player.velX /= pow2Divisor;
        player.velZ /= pow2Divisor;
    }

    const float speed = std::sqrt(player.velX * player.velX + player.velZ * player.velZ);
    if (speed > player.maxSpeed && speed > 0.0001f) {
        player.velX = (player.velX / speed) * player.maxSpeed;
        player.velZ = (player.velZ / speed) * player.maxSpeed;
    }

    const float activeMaxSpeed = player.inquicksand ? 20.0f : player.maxSpeed;
    const float speed2 = std::sqrt(player.velX * player.velX + player.velZ * player.velZ);
    if (speed2 > activeMaxSpeed && speed2 > 0.0001f) {
        player.velX = (player.velX / speed2) * activeMaxSpeed;
        player.velZ = (player.velZ / speed2) * activeMaxSpeed;
    }

    player.pos.x += player.velX * dt;
    player.pos.z += player.velZ * dt;

    float angle = 0.0f;
    if (IsKeyDown(KEY_E)) angle += rotateSpeed * dt * 120.0f;
    if (IsKeyDown(KEY_Q)) angle -= rotateSpeed * dt * 120.0f;

    const float wheel = GetMouseWheelMove();
    if (wheel > 0.0f and cameraOffset.y > 40.03f) {
        cameraOffset.x /= 1.03f;
        cameraOffset.y /= 1.03f;
        cameraOffset.z /= 1.03f;

        camera.position.x = camera.target.x + cameraOffset.x;
        camera.position.y = camera.target.y + cameraOffset.y;
        camera.position.z = camera.target.z + cameraOffset.z;
    } else if (wheel < 0.0f and cameraOffset.y < 1500.03f) {
        cameraOffset.x *= 1.03f;
        cameraOffset.y *= 1.03f;
        cameraOffset.z *= 1.03f;

        camera.position.x = camera.target.x + cameraOffset.x;
        camera.position.y = camera.target.y + cameraOffset.y;
        camera.position.z = camera.target.z + cameraOffset.z;
    }

    if (angle != 0.0f) {
        const float cosA = std::cos(angle);
        const float sinA = std::sin(angle);
        const float newX = cameraOffset.x * cosA - cameraOffset.z * sinA;
        const float newZ = cameraOffset.x * sinA + cameraOffset.z * cosA;
        cameraOffset.x = newX;
        cameraOffset.z = newZ;
    }

    // Gravity & vertical velocity integration (keep in sync with ResolvePlayerLevelCollisions)
    if (!player.gravity.empty()) {
        if (player.gravity.size() > 1) {
            player.gravity[0] += player.gravity[1] * dt;
        }

        const float g = player.gravity[0];
        player.velocityY += g * dt;
        const bool hasJerk = (player.gravity.size() > 1 && player.gravity[1] != 0.0f);
        if (!hasJerk && player.velocityY > 0.0f) {
            player.velocityY += g * dt; // faster fall when falling (no jerk)
        }
    }

    player.pos.y -= player.velocityY * dt;

    camera.target = player.pos;
    camera.position = {
        player.pos.x + cameraOffset.x,
        player.pos.y + cameraOffset.y,
        player.pos.z + cameraOffset.z
    };
}

void UpdatePlayer(Player& player, GameCamera& gameCamera, float dt) {
    UpdatePlayer(player, gameCamera.camera, gameCamera.offset, gameCamera.rotateSpeed, dt);
}

void DrawPlayer(const Player& player) {
    DrawSphere(player.pos, player.radius, player.color);
    DrawSphereWires(player.pos, player.radius * 1.02f, 12, 12, BLACK);
}