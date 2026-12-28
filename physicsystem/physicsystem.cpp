#include "physicsystem/physicsystem.h"
#include "Collisionsystem/colliionsysem.h"

#include <cmath>
#include <cstddef>
#include <limits>

namespace {

int ClampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

} // namespace

void ApplySurfaceProperties(Player& player, float tileType) {
    if (tileType == 1.0f) {
        player.accel = 45000.0f;
        player.slideRate = 64.0f;
    } else if (tileType == 2.0f || tileType == 20.0f) {
        player.accel = 2500.0f;
        player.slideRate = 3.0f;
    } else if (tileType == 5.0f) {
        player.accel = 1000.0f;
        player.slideRate = -0.6f;
    }
}

void RespawnPlayer(Player& player, const Level& level) {
    bool found = false;
    float bestDistSq = std::numeric_limits<float>::max();
    Vector3 targetPos = player.pos;

    for (int x = 0; x < gridSizeX; ++x) {
        for (int y = 0; y < gridSizeY; ++y) {
            for (int z = 0; z < gridSizeZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                if (level.tilemap_type[idx] != gCollisionConfig.activatedCheckpointType) continue;

                const Vector3& pos = level.cubePositions[idx];
                const Vector3& size = level.cubeSizes[idx];

                const float dx = pos.x - player.pos.x;
                const float dy = pos.y - player.pos.y;
                const float dz = pos.z - player.pos.z;
                const float distSq = dx * dx + dy * dy + dz * dz;

                if (!found || distSq < bestDistSq) {
                    bestDistSq = distSq;
                    targetPos = {
                        pos.x,
                        pos.y + size.y * 0.5f + player.radius + gCollisionConfig.checkpointRespawnLift,
                        pos.z
                    };
                    found = true;
                }
            }
        }
    }

    if (found) {
        player.pos = targetPos;
        player.velX = 0.0f;
        player.velZ = 0.0f;
        player.velocityY = 0.0f;
    } else {
        RespawnPlayer(player);
    }
}

void ApplyEquipmentLiftPhysics(Player& player, const Level& level, float dt) {
    if (!(player.equipment == 4.0f && IsKeyDown(KEY_LEFT_SHIFT))) return;

    const float liftRadius = player.radius * 1.1f;
    const float reachLift = liftRadius + tileSpacing * 1.0f;

    const int liftMinGX = ClampInt(static_cast<int>(std::floor((player.pos.x - reachLift) / tileSpacing)), 0, gridSizeX - 1);
    const int liftMaxGX = ClampInt(static_cast<int>(std::floor((player.pos.x + reachLift) / tileSpacing)), 0, gridSizeX - 1);
    const int liftMinGY = ClampInt(static_cast<int>(std::floor((player.pos.y - reachLift) / tileSpacing)), 0, gridSizeY - 1);
    const int liftMaxGY = ClampInt(static_cast<int>(std::floor((player.pos.y + reachLift) / tileSpacing)), 0, gridSizeY - 1);
    const int liftMinGZ = ClampInt(static_cast<int>(std::floor((player.pos.z - reachLift) / tileSpacing)), 0, gridSizeZ - 1);
    const int liftMaxGZ = ClampInt(static_cast<int>(std::floor((player.pos.z + reachLift) / tileSpacing)), 0, gridSizeZ - 1);

    bool liftedThisFrame = false;
    for (int x = liftMinGX; x <= liftMaxGX && !liftedThisFrame; ++x) {
        for (int y = liftMinGY; y <= liftMaxGY && !liftedThisFrame; ++y) {
            for (int z = liftMinGZ; z <= liftMaxGZ && !liftedThisFrame; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                const float tileType = level.tilemap_type[idx];
                if (tileType <= 0.0f || tileType != 20.0f) continue;

                const Vector3& cubePos = level.cubePositions[idx];
                const Vector3& cubeSize = level.cubeSizes[idx];

                const float halfX = cubeSize.x * 0.5f;
                const float halfY = cubeSize.y * 0.5f;
                const float halfZ = cubeSize.z * 0.5f;

                BoundingBox cubeBox = {
                    { cubePos.x - halfX, cubePos.y - halfY, cubePos.z - halfZ },
                    { cubePos.x + halfX, cubePos.y + halfY, cubePos.z + halfZ }
                };

                if (CheckCollisionBoxSphere(cubeBox, player.pos, liftRadius) && player.velocityY > -500.0f) {
                    player.velocityY -= 17000.0f * dt;
                    liftedThisFrame = true;
                }
            }
        }
    }
}