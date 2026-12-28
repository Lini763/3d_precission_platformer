#include "Collisionsystem/colliionsysem.h"
#include "physicsystem/physicsystem.h"

#include <cmath>
#include <cstddef>

namespace {

void ResetGravityAccelIfJerkActive(Player& player) {
    if (player.gravity.size() > 1 && player.gravity[1] > 0.0f) {
        player.gravity[0] = 0.0f;
    }
}

} // namespace

bool ResolveVerticalPlayerCollisions(
    Player& player,
    Level& level,
    const CollisionGridBounds& bounds,
    bool& groundedOnSurface,
    float& groundedTileType
) {
    for (int x = bounds.minGX; x <= bounds.maxGX; ++x) {
        for (int y = bounds.minGY; y <= bounds.maxGY; ++y) {
            for (int z = bounds.minGZ; z <= bounds.maxGZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                const float tileType = level.tilemap_type[idx];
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
                                return false;
                            }
                            player.pos.y = maxY + player.radius;
                            player.velocityY = 0.0f;
                            ResetGravityAccelIfJerkActive(player);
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
                                return false;
                            }

                            if (ny > 0.7f) {
                                const float penetration = player.radius - dist;
                                player.pos.y += ny * penetration;
                                player.velocityY = 0.0f;
                                ResetGravityAccelIfJerkActive(player);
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
                            ResetGravityAccelIfJerkActive(player);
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

    return true;
}