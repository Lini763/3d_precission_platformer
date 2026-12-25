#include "colliionsysem.h"
#include "physicsystem.h"

#include <cmath>
#include <cstddef>

namespace {

int ClampInt(int v, int lo, int hi) {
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

} // namespace

void ResolvePlayerLevelCollisions(Player& player, Level& level, float dt) {
    if (level.tilemap_type.size() != gridVoxelCount) return;

    static bool hasPrevVoxel = false;
    static std::size_t prevVoxelIdx = 0;
    static float prevTileType = 0.0f;

    bool groundedOnSurface = false;
    float groundedTileType = 0.0f;
    bool hasPendingVerticalVelocity = false;
    float pendingVerticalVelocity = player.velocityY;

    // Local voxel bounds around the player (pad by 2 voxels for ledge/radius margin)
    const float reachXZ = player.radius + tileSpacing * 2.0f;
    const float reachY  = player.radius + tileSpacing * 2.0f;

    const int minGX = ClampInt(static_cast<int>(std::floor((player.pos.x - reachXZ) / tileSpacing)), 0, gridSizeX - 1);
    const int maxGX = ClampInt(static_cast<int>(std::floor((player.pos.x + reachXZ) / tileSpacing)), 0, gridSizeX - 1);
    const int minGY = ClampInt(static_cast<int>(std::floor((player.pos.y - reachY)  / tileSpacing)), 0, gridSizeY - 1);
    const int maxGY = ClampInt(static_cast<int>(std::floor((player.pos.y + reachY)  / tileSpacing)), 0, gridSizeY - 1);
    const int minGZ = ClampInt(static_cast<int>(std::floor((player.pos.z - reachXZ) / tileSpacing)), 0, gridSizeZ - 1);
    const int maxGZ = ClampInt(static_cast<int>(std::floor((player.pos.z + reachXZ) / tileSpacing)), 0, gridSizeZ - 1);

    // 1. Horizontal (X and Z) collision pass first.
    CoinCollision(player, level);

    for (int x = minGX; x <= maxGX; ++x) {
        for (int y = minGY; y <= maxGY; ++y) {
            for (int z = minGZ; z <= maxGZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                float tileType = level.tilemap_type[idx];
                if (tileType <= 0.0f) continue;

                const Vector3& cubePos = level.cubePositions[idx];
                const Vector3& cubeSize = level.cubeSizes[idx];

                const float halfX = cubeSize.x * 0.5f;
                const float halfY = cubeSize.y * 0.5f;
                const float halfZ = cubeSize.z * 0.5f;

                BoundingBox cubeBox = {
                    { cubePos.x - halfX, cubePos.y - halfY, cubePos.z - halfZ },
                    { cubePos.x + halfX, cubePos.y + halfY, cubePos.z + halfZ }
                };

                const float effectiveRadius = (tileType == 20.0f) ? (player.radius + 16.0f) : player.radius;
                const bool isColliding = CheckCollisionBoxSphere(cubeBox, player.pos, effectiveRadius);

                if (isColliding && IsSolidSurfaceTile(tileType)) {
                    const bool voxelChanged = !hasPrevVoxel || (prevVoxelIdx != idx) || (prevTileType != tileType);
                    if (voxelChanged) {
                        hasPrevVoxel = true;
                        prevVoxelIdx = idx;
                        prevTileType = tileType;
                    }

                    const float minX = cubePos.x - halfX;
                    const float maxX = cubePos.x + halfX;
                    const float minY = cubePos.y - halfY;
                    const float maxY = cubePos.y + halfY;
                    const float minZ = cubePos.z - halfZ;
                    const float maxZ = cubePos.z + halfZ;

                    const float closestX = (player.pos.x < minX) ? minX : ((player.pos.x > maxX) ? maxX : player.pos.x);
                    const float closestY = (player.pos.y < minY) ? minY : ((player.pos.y > maxY) ? maxY : player.pos.y);
                    const float closestZ = (player.pos.z < minZ) ? minZ : ((player.pos.z > maxZ) ? maxZ : player.pos.z);

                    const float dx = player.pos.x - closestX;
                    const float dy = player.pos.y - closestY;
                    const float dz = player.pos.z - closestZ;
                    const float distSq = dx * dx + dy * dy + dz * dz;

                    if (distSq < effectiveRadius * effectiveRadius) {
                        const float dist = sqrtf(distSq);

                        const float playerBottomY = player.pos.y - player.radius;
                        const float ledgeSnapTolerance = fmaxf(player.radius * 0.45f, 12.0f);
                        const bool overTopRim = (player.pos.x >= minX - player.radius * 0.25f) &&
                                                (player.pos.x <= maxX + player.radius * 0.25f) &&
                                                (player.pos.z >= minZ - player.radius * 0.25f) &&
                                                (player.pos.z <= maxZ + player.radius * 0.25f);
                        const bool nearTopLedge = overTopRim &&
                                                  (player.velocityY >= -50.0f) &&
                                                  (maxY - playerBottomY <= ledgeSnapTolerance) &&
                                                  (player.pos.y >= maxY - player.radius * 0.25f);

                        if (tileType != 20.0f && nearTopLedge) {
                            continue;
                        }

                        if (dist > 0.0001f) {
                            const float nx = dx / dist;
                            const float ny = dy / dist;
                            const float nz = dz / dist;

                            const bool applyHorizontal = (fabsf(ny) < 0.7f);
                            if (applyHorizontal) {
                                const float horizLen = sqrtf(nx * nx + nz * nz);
                                if (horizLen > 0.0001f) {
                                    const float hnx = nx / horizLen;
                                    const float hnz = nz / horizLen;

                                    if (tileType == 20.0f) {
                                        const float depthIntoBox = player.radius - dist;
                                        if (depthIntoBox > 5.0f) {
                                            const float pushOut = depthIntoBox - 5.0f;
                                            player.pos.x += hnx * pushOut;
                                            player.pos.z += hnz * pushOut;
                                            if (hnx * player.velX < 0.0f) player.velX = 0.0f;
                                            if (hnz * player.velZ < 0.0f) player.velZ = 0.0f;
                                        }
                                    } else {
                                        const float penetration = player.radius - dist;
                                        player.pos.x += hnx * penetration;
                                        player.pos.z += hnz * penetration;
                                        if (tileType != 2.0f) {
                                            if (hnx * player.velX < 0.0f) player.velX = 0.0f;
                                            if (hnz * player.velZ < 0.0f) player.velZ = 0.0f;
                                        } else {
                                            player.velX *= 0.85f;
                                            player.velZ *= 0.85f;
                                        }
                                    }
                                }
                            }
                        } else {
                            const float dLeft   = player.pos.x - minX;
                            const float dRight  = maxX - player.pos.x;
                            const float dBack   = player.pos.z - minZ;
                            const float dFront  = maxZ - player.pos.z;

                            float minDist = dLeft;
                            int axis = 0;
                            float push = -(dLeft + player.radius);

                            if (dRight < minDist) { minDist = dRight; axis = 0; push =  (dRight + player.radius); }
                            if (dBack  < minDist) { minDist = dBack;  axis = 2; push = -(dBack  + player.radius); }
                            if (dFront < minDist) { minDist = dFront; axis = 2; push =  (dFront + player.radius); }

                            if (tileType == 20.0f) {
                                const float depthInside = fabsf(push);
                                if (depthInside > 5.0f) {
                                    const float sign = (push >= 0.0f) ? 1.0f : -1.0f;
                                    const float clampedPush = sign * (depthInside - 5.0f);
                                    if (axis == 0) {
                                        player.pos.x += clampedPush;
                                        if (player.equipment == 4.0f) player.pos.y += clampedPush;
                                        player.velX = 0.0f;
                                    } else {
                                        player.pos.z += clampedPush;
                                        player.velZ = 0.0f;
                                        if (player.equipment == 4.0f) player.pos.y += clampedPush;
                                    }
                                }
                            } else {
                                if (axis == 0) {
                                    player.pos.x += push;
                                    if (player.equipment == 4.0f) player.pos.y += push;
                                    player.velX = 0.0f;
                                } else {
                                    player.pos.z += push;
                                    player.velZ = 0.0f;
                                    if (player.equipment == 4.0f) player.pos.y += push;
                                }
                            }
                        }
                    }
                }

                if (isColliding && tileType == 3.0f && IsKeyDown(KEY_SPACE)) {
                    pendingVerticalVelocity = -15.0f;
                    hasPendingVerticalVelocity = true;
                }

                if (isColliding && tileType == 4.0f) {
                    RespawnPlayer(player, level);
                    return;
                }

                if (isColliding && tileType == gCollisionConfig.deactivatedCheckpointType) {
                    for (std::size_t i = 0; i < gridVoxelCount; ++i) {
                        if (level.tilemap_type[i] == gCollisionConfig.activatedCheckpointType) {
                            level.tilemap_type[i] = gCollisionConfig.deactivatedCheckpointType;
                            level.cubecollors[i].g = 100;
                            level.cubecollors[i].b = 200;
                            SyncMergedWireColorsForVoxel(level, i, level.cubecollors[i]);
                        }
                    }
                    level.tilemap_type[idx] = gCollisionConfig.activatedCheckpointType;
                    tileType = gCollisionConfig.activatedCheckpointType;
                    level.cubecollors[idx].g = 200;
                    level.cubecollors[idx].b = 100;
                    SyncMergedWireColorsForVoxel(level, idx, level.cubecollors[idx]);
                }
            }
        }
    }

    // Apply vertical velocity after horizontal collision, before vertical collision.
    if (hasPendingVerticalVelocity) {
        player.velocityY = pendingVerticalVelocity;
    }

    // 2. Vertical (Y) collision pass second (tileType 20.0f has no vertical collision).
    for (int x = minGX; x <= maxGX; ++x) {
        for (int y = minGY; y <= maxGY; ++y) {
            for (int z = minGZ; z <= maxGZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                float tileType = level.tilemap_type[idx];
                if (tileType <= 0.0f) continue;

                const Vector3& cubePos = level.cubePositions[idx];
                const Vector3& cubeSize = level.cubeSizes[idx];

                const float halfX = cubeSize.x * 0.5f;
                const float halfY = cubeSize.y * 0.5f;
                const float halfZ = cubeSize.z * 0.5f;

                BoundingBox cubeBox = {
                    { cubePos.x - halfX, cubePos.y - halfY, cubePos.z - halfZ },
                    { cubePos.x + halfX, cubePos.y + halfY, cubePos.z + halfZ }
                };

                const float effectiveRadius = (tileType == 20.0f) ? (player.radius + 16.0f) : player.radius;
                const bool isColliding = CheckCollisionBoxSphere(cubeBox, player.pos, effectiveRadius);

                if (isColliding) {
                    if (tileType == 9.0f) player.equipment = 1.0f;
                    if (tileType == 10.0f) player.equipment = 2.0f;
                    if (tileType == 11.0f) player.equipment = 3.0f;
                    if (tileType == 12.0f) player.equipment = 4.0f;
                }

                if (tileType == 20.0f) continue;

                if (isColliding && IsSolidSurfaceTile(tileType)) {
                    const float minX = cubePos.x - halfX;
                    const float maxX = cubePos.x + halfX;
                    const float minY = cubePos.y - halfY;
                    const float maxY = cubePos.y + halfY;
                    const float minZ = cubePos.z - halfZ;
                    const float maxZ = cubePos.z + halfZ;

                    const float closestX = (player.pos.x < minX) ? minX : ((player.pos.x > maxX) ? maxX : player.pos.x);
                    const float closestY = (player.pos.y < minY) ? minY : ((player.pos.y > maxY) ? maxY : player.pos.y);
                    const float closestZ = (player.pos.z < minZ) ? minZ : ((player.pos.z > maxZ) ? maxZ : player.pos.z);

                    const float dx = player.pos.x - closestX;
                    const float dy = player.pos.y - closestY;
                    const float dz = player.pos.z - closestZ;
                    const float distSq = dx * dx + dy * dy + dz * dz;

                    if (distSq < effectiveRadius * effectiveRadius) {
                        const float dist = sqrtf(distSq);

                        const float playerBottomY = player.pos.y - player.radius;
                        const float ledgeSnapTolerance = fmaxf(player.radius * 0.45f, 12.0f);
                        const bool overTopRim = (player.pos.x >= minX - player.radius * 0.25f) &&
                                                (player.pos.x <= maxX + player.radius * 0.25f) &&
                                                (player.pos.z >= minZ - player.radius * 0.25f) &&
                                                (player.pos.z <= maxZ + player.radius * 0.25f);
                        const bool nearTopLedge = overTopRim &&
                                                  (player.velocityY >= -50.0f) &&
                                                  (maxY - playerBottomY <= ledgeSnapTolerance) &&
                                                  (player.pos.y >= maxY - player.radius * 0.25f);

                        if (nearTopLedge) {
                            if (tileType == 6.0f && fabsf(player.velocityY) > 1320.0f) {
                                RespawnPlayer(player, level);
                                return;
                            }
                            player.pos.y = maxY + player.radius;
                            player.velocityY = 0.0f;
                            if (IsKeyDown(KEY_SPACE)) player.velocityY = -780.0f;
                            else if (IsKeyDown(KEY_LEFT_SHIFT) && player.equipment == 2.0f) {
                                player.velocityY = -1200.0f;
                            }
                            groundedOnSurface = true;
                            groundedTileType = tileType;
                            continue;
                        }

                        if (dist > 0.0001f) {
                            const float ny = dy / dist;

                            if (tileType == 6.0f && ny > 0.7f && fabsf(player.velocityY) > 1320.0f) {
                                RespawnPlayer(player, level);
                                return;
                            }

                            if (ny > 0.7f) {
                                const float penetration = player.radius - dist;
                                player.pos.y += ny * penetration;
                                player.velocityY = 0.0f;
                                if (IsKeyDown(KEY_SPACE)) player.velocityY = -780.0f;
                                else if (IsKeyDown(KEY_LEFT_SHIFT) && player.equipment == 2.0f) {
                                    player.velocityY = -1200.0f;
                                }
                                groundedOnSurface = true;
                                groundedTileType = tileType;
                            } else if (ny < -0.7f) {
                                const float penetration = player.radius - dist;
                                player.pos.y += ny * penetration;
                                if (player.velocityY < 0.0f) player.velocityY = 0.0f;
                            } else if (!groundedOnSurface && IsSlideSurfaceTile(tileType)) {
                                groundedTileType = tileType;
                            }
                        } else {
                            const float dBottom = player.pos.y - minY;
                            const float dTop    = maxY - player.pos.y;
                            const float push    = (dTop < dBottom) ? (dTop + player.radius) : -(dBottom + player.radius);

                            player.pos.y += push;
                            player.velocityY = 0.0f;
                            if (push > 0.0f) {
                                if (IsKeyDown(KEY_SPACE)) player.velocityY = 1220.0f;
                                groundedOnSurface = true;
                                groundedTileType = tileType;
                            }
                        }
                    }
                }
            }
        }
    }

    // 3. Extra lift physics moved to physicsystem.cpp.
    ApplyEquipmentLiftPhysics(player, level, dt);

    if (groundedTileType != 0.0f) {
        ApplySurfaceProperties(player, groundedTileType);
    }
    if (player.pos.y <= 0.0f) {
        RespawnPlayer(player, level);
    }
}

void CoinCollision(Player& player, Level& level) {
    for (std::size_t i = 0; i < level.mergedCylinders.size(); ) {
        const MergedCylinder& cyl = level.mergedCylinders[i];

        // Match the rotated-coin geometry from RebuildMergedWires:
        // start/end run along X (thickness), radius extends along Y and Z.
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
            // Delete the coin by swapping with the last element and popping (fast O(1))
            level.mergedCylinders[i] = level.mergedCylinders.back();
            level.mergedCylinders.pop_back();
            player.coins += 1.0f;
            continue;
        }

        ++i;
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

    const int minGX = ClampInt(static_cast<int>(std::floor((camPos.x - camRadius) / tileSpacing)), 0, gridSizeX - 1);
    const int maxGX = ClampInt(static_cast<int>(std::floor((camPos.x + camRadius) / tileSpacing)), 0, gridSizeX - 1);
    const int minGY = ClampInt(static_cast<int>(std::floor((camPos.y - camRadius) / tileSpacing)), 0, gridSizeY - 1);
    const int maxGY = ClampInt(static_cast<int>(std::floor((camPos.y + camRadius) / tileSpacing)), 0, gridSizeY - 1);
    const int minGZ = ClampInt(static_cast<int>(std::floor((camPos.z - camRadius) / tileSpacing)), 0, gridSizeZ - 1);
    const int maxGZ = ClampInt(static_cast<int>(std::floor((camPos.z + camRadius) / tileSpacing)), 0, gridSizeZ - 1);

    bool collided = false;
    for (int x = minGX - 2; x <= maxGX + 2 && !collided; ++x) {
        for (int y = minGY - 2; y <= maxGY + 2 && !collided; ++y) {
            for (int z = minGZ - 2; z <= maxGZ + 2 && !collided; ++z) {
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