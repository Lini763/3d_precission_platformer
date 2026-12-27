#include "camera/camera.h"
#include "player/player.h"
#include "raymath.h"

GameCamera InitGameCamera(const Vector3& targetPos, Vector3& offset, float rotateSpeed) {
    GameCamera gameCamera{};
    gameCamera.offset = offset;
    gameCamera.rotateSpeed = rotateSpeed;

    gameCamera.camera.target = targetPos;
    gameCamera.camera.position = Vector3Add(targetPos, offset);
    gameCamera.camera.up = { 0.0f, 1.0f, 0.0f };
    gameCamera.camera.fovy = 45.0f;
    gameCamera.camera.projection = CAMERA_PERSPECTIVE;

    return gameCamera;
}

void UpdateGameCamera(GameCamera& gameCamera, const Player& player, float dt) {
    (void)dt;
    gameCamera.camera.target = player.pos;
    gameCamera.camera.position.x = player.pos.x + gameCamera.offset.x;
    gameCamera.camera.position.y = player.pos.y + gameCamera.offset.y;
    gameCamera.camera.position.z = player.pos.z + gameCamera.offset.z;
}