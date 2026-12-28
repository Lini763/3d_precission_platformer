#include "Collisionsystem/colliionsysem.h"
#include "physicsystem/physicsystem.h"
#include <cmath>
#include <cstddef>

int CollisionClampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

bool IsSolidSurfaceTile(float tileType) {
    return tileType == 1.0f || tileType == 2.0f || tileType == 5.0f ||
           tileType == 6.0f || tileType == 20.0f || tileType == 21.0f;
}

bool IsSlideSurfaceTile(float tileType) {
    return tileType == 1.0f || tileType == 2.0f || tileType == 5.0f ||
           tileType == 20.0f || tileType == 21.0f;
}

void SyncMergedWireColorsForVoxel(Level& level, std::size_t voxelIdx, Color newColor) {
    const Vector3& pos = level.cubePositions[voxelIdx];
    for (MergedBox& box : level.mergedWires) {
        const float halfX = box.size.x * 0.5f;
        const float halfY = box.size.y * 0.5f;
        const float halfZ = box.size.z * 0.5f;

        if (pos.x >= box.center.x - halfX && pos.x <= box.center.x + halfX &&
            pos.y >= box.center.y - halfY && pos.y <= box.center.y + halfY &&
            pos.z >= box.center.z - halfZ && pos.z <= box.center.z + halfZ) {
            box.color = newColor;
        }
    }
}

CollisionGridBounds ComputePlayerCollisionBounds(const Player& player) {
    const float reachXZ = player.radius + tileSpacing * 2.0f;
    const float reachY  = player.radius + tileSpacing * 2.0f;

    CollisionGridBounds b{};
    b.minGX = CollisionClampInt(static_cast<int>(std::floor((player.pos.x - reachXZ) / tileSpacing)), 0, gridSizeX - 1);
    b.maxGX = CollisionClampInt(static_cast<int>(std::floor((player.pos.x + reachXZ) / tileSpacing)), 0, gridSizeX - 1);
    b.minGY = CollisionClampInt(static_cast<int>(std::floor((player.pos.y - reachY)  / tileSpacing)), 0, gridSizeY - 1);
    b.maxGY = CollisionClampInt(static_cast<int>(std::floor((player.pos.y + reachY)  / tileSpacing)), 0, gridSizeY - 1);
    b.minGZ = CollisionClampInt(static_cast<int>(std::floor((player.pos.z - reachXZ) / tileSpacing)), 0, gridSizeZ - 1);
    b.maxGZ = CollisionClampInt(static_cast<int>(std::floor((player.pos.z + reachXZ) / tileSpacing)), 0, gridSizeZ - 1);
    return b;
}

bool CheckQuicksandCollision(Player& player, const Level& level, float dt) {
    player.inquicksand = false;

    if (level.tilemap_type.size() != gridVoxelCount) {
        return false;
    }

    const CollisionGridBounds bounds = ComputePlayerCollisionBounds(player);

    for (int x = bounds.minGX; x <= bounds.maxGX; ++x) {
        for (int y = bounds.minGY; y <= bounds.maxGY; ++y) {
            for (int z = bounds.minGZ; z <= bounds.maxGZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                if (level.tilemap_type[idx] != 13.0f) continue;

                const Vector3& cubePos = level.cubePositions[idx];
                const Vector3& cubeSize = level.cubeSizes[idx];

                const BoundingBox box{
                    { cubePos.x - cubeSize.x * 0.5f, cubePos.y - cubeSize.y * 0.5f, cubePos.z - cubeSize.z * 0.5f },
                    { cubePos.x + cubeSize.x * 0.5f, cubePos.y + cubeSize.y * 0.5f, cubePos.z + cubeSize.z * 0.5f }
                };

                if (CheckCollisionBoxSphere(box, player.pos, player.radius)) {
                    player.inquicksand = true;
                    if (IsKeyPressed(KEY_SPACE)) {
                        player.velocityY = player.quicksandjump;
                        player.quicksandjump = 50.0f;
                    }
                    player.velocityY -= 1700.0f * dt;
                    if (player.velocityY > 0.0f) {
                        player.velocityY -= 1700.0f * dt;
                    }
                    if (player.velocityY > 30.0f) {
                        player.velocityY -= 20.0f * dt;
                    }
                    if (player.velocityY > 50.0f) {
                        player.velocityY = 50.0f;
                    }
                    return true;
                }
            }
        }
    }

    return false;
}

void ResolvePlayerLevelCollisions(Player& player, Level& level, std::vector<Enemy>& enemies, float dt) {
    if (level.tilemap_type.size() != gridVoxelCount) return;

    const CollisionGridBounds bounds = ComputePlayerCollisionBounds(player);

    bool hasPendingVerticalVelocity = false;
    float pendingVerticalVelocity = player.velocityY;

    CoinCollision(player, level);
    CheckQuicksandCollision(player, level, dt);
    GravityZoneCollision(player, level);

    if (!ResolveHorizontalPlayerCollisions(player, level, enemies, bounds, hasPendingVerticalVelocity, pendingVerticalVelocity)) {
        return;
    }

    if (hasPendingVerticalVelocity) {
        player.velocityY = pendingVerticalVelocity;
    }

    bool groundedOnSurface = false;
    float groundedTileType = 0.0f;

    if (!ResolveVerticalPlayerCollisions(player, level, bounds, groundedOnSurface, groundedTileType)) {
        return;
    }

    ApplyEquipmentLiftPhysics(player, level, dt);

    if (groundedTileType != 0.0f) {
        ApplySurfaceProperties(player, groundedTileType);
    }
    if (player.pos.y <= 0.0f) {
        RespawnPlayer(player, level);
        ReloadEnemies(enemies, level);
    }
}

void CoinCollision(Player& player, Level& level) {
    for (std::size_t i = 0; i < level.mergedCylinders.size(); ) {
        const MergedCylinder& cyl = level.mergedCylinders[i];

        const float r = (cyl.radiusBottom > cyl.radiusTop) ? cyl.radiusBottom : cyl.radiusTop;
        const float minX = (cyl.start.x < cyl.end.x) ? cyl.start.x : cyl.end.x;
        const float maxX = (cyl.start.x > cyl.end.x) ? cyl.start.x : cyl.end.x;
        const float centerY = (cyl.start.y + cyl.end.y) * 0.5f;
        const float centerZ = (cyl.start.z + cyl.end.z) * 0.5f;

        const BoundingBox coinBox{
            { minX, centerY - r, centerZ - r },
            { maxX, centerY + r, centerZ + r }
        };

        if (CheckCollisionBoxSphere(coinBox, player.pos, player.radius)) {
            level.mergedCylinders[i] = level.mergedCylinders.back();
            level.mergedCylinders.pop_back();
            player.coins += 1.0f;
            continue;
        }

        ++i;
    }
}

void GravityZoneCollision(Player& player, const Level& level) {
    if (level.tilemap_type.size() != gridVoxelCount ||
        level.cubePositions.size() != gridVoxelCount ||
        level.cubeSizes.size() != gridVoxelCount) {
        return;
    }

    for (std::size_t idx : level.gravityZoneIndices) {
        if (idx >= gridVoxelCount || level.tilemap_type[idx] != 24.0f) continue;

        const Vector3& p = level.cubePositions[idx];
        const Vector3& h = {
            level.cubeSizes[idx].x * 0.5f,
            level.cubeSizes[idx].y * 0.5f,
            level.cubeSizes[idx].z * 0.5f
        };

        const BoundingBox box{
            { p.x - h.x, p.y - h.y, p.z - h.z },
            { p.x + h.x, p.y + h.y, p.z + h.z }
        };

        if (CheckCollisionBoxSphere(box, player.pos, player.radius)) {
            if (player.gravity.size() < 2) player.gravity.resize(2, 0.0f);
            player.gravity[1] = 12000.0f;
            return;
        }
    }
}

void EnemyCollision(Player& player, const Level& level, std::vector<Enemy>& enemies) {
    for (const Enemy& enemy : enemies) {
        if (!enemy.alive) continue;

        if (CheckCollisionSpheres(player.pos, player.radius, enemy.pos, enemy.radius)) {
            RespawnPlayer(player, level);
            ReloadEnemies(enemies, level);
            return;
        }
    }
}

void ResolveCameraLevelCollisions(GameCamera& gameCamera, const Level& level, float dt) {
    if (level.tilemap_type.size() != gridVoxelCount) return;

    static float hitCooldown = 0.0f;
    if (hitCooldown > 0.0f) {
        hitCooldown -= dt;
        if (hitCooldown < 0.0f) hitCooldown = 0.0f;
    }

    const Vector3& camPos = gameCamera.camera.position;
    const float camRadius = gCollisionConfig.cameraCollisionRadius;

    const int minGX = CollisionClampInt(static_cast<int>(std::floor((camPos.x - camRadius) / tileSpacing)) - 2, 0, gridSizeX - 1);
    const int maxGX = CollisionClampInt(static_cast<int>(std::floor((camPos.x + camRadius) / tileSpacing)) + 2, 0, gridSizeX - 1);
    const int minGY = CollisionClampInt(static_cast<int>(std::floor((camPos.y - camRadius) / tileSpacing)) - 2, 0, gridSizeY - 1);
    const int maxGY = CollisionClampInt(static_cast<int>(std::floor((camPos.y + camRadius) / tileSpacing)) + 2, 0, gridSizeY - 1);
    const int minGZ = CollisionClampInt(static_cast<int>(std::floor((camPos.z - camRadius) / tileSpacing)) - 2, 0, gridSizeZ - 1);
    const int maxGZ = CollisionClampInt(static_cast<int>(std::floor((camPos.z + camRadius) / tileSpacing)) + 2, 0, gridSizeZ - 1);

    bool collided = false;
    for (int x = minGX; x <= maxGX && !collided; ++x) {
        for (int y = minGY; y <= maxGY && !collided; ++y) {
            for (int z = minGZ; z <= maxGZ && !collided; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                const float tileType = level.tilemap_type[idx];
                if (!IsSolidSurfaceTile(tileType) || tileType == 21.0f) continue;

                const Vector3& pos = level.cubePositions[idx];
                const Vector3& size = level.cubeSizes[idx];

                const float halfX = size.x * 0.5f;
                const float halfY = size.y * 0.5f;
                const float halfZ = size.z * 0.5f;

                BoundingBox cubeBox = {
                    { pos.x - halfX, pos.y - halfY, pos.z - halfZ },
                    { pos.x + halfX, pos.y + halfY, pos.z + halfZ }
                };

                if (CheckCollisionBoxSphere(cubeBox, camPos, camRadius)) {
                    collided = true;
                }
            }
        }
    }

    if (collided && hitCooldown <= 0.0f) {
        gameCamera.offset.x /= 1.1f;
        gameCamera.offset.y /= 1.1f;
        gameCamera.offset.z /= 1.1f;
        hitCooldown = gCollisionConfig.cameraCollisionCooldown;

        gameCamera.camera.position.x = gameCamera.camera.target.x + gameCamera.offset.x;
        gameCamera.camera.position.y = gameCamera.camera.target.y + gameCamera.offset.y;
        gameCamera.camera.position.z = gameCamera.camera.target.z + gameCamera.offset.z;
    }
}