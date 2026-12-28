#include "Collisionsystem/colliionsysem.h"
#include "physicsystem/physicsystem.h"

#include <cmath>
#include <cstddef>
namespace {

inline float ClampFloat(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

inline bool HasValidHorizontalLevelArrays(const Level& level) {
    return level.tilemap_type.size() == gridVoxelCount &&
           level.cubePositions.size() == gridVoxelCount &&
           level.cubeSizes.size() == gridVoxelCount &&
           level.cubecollors.size() == gridVoxelCount;
}

} // namespace

bool ResolveHorizontalPlayerCollisions(
    Player& player,
    Level& level,
    std::vector<Enemy>& enemies,
    const CollisionGridBounds& bounds,
    bool& hasPendingVerticalVelocity,
    float& pendingVerticalVelocity
) {
    if (bounds.minGX > bounds.maxGX || bounds.minGY > bounds.maxGY || bounds.minGZ > bounds.maxGZ) {
        return true;
    }
    if (!HasValidHorizontalLevelArrays(level)) {
        return true;
    }

    static bool hasPrevVoxel = false;
    static std::size_t prevVoxelIdx = 0;
    static float prevTileType = 0.0f;

    const Vector3 pos = player.pos;
    const float radius = player.radius;
    const float playerBottomY = pos.y - radius;
    const float ledgeSnapTolerance = fmaxf(radius * 0.45f, 12.0f);
    const float rimPad = radius * 0.25f;
    const bool climbEquip = (player.equipment == 4.0f);
    const bool spaceDown = IsKeyDown(KEY_SPACE);

    for (int x = bounds.minGX; x <= bounds.maxGX; ++x) {
        for (int y = bounds.minGY; y <= bounds.maxGY; ++y) {
            for (int z = bounds.minGZ; z <= bounds.maxGZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                float tileType = level.tilemap_type[idx];
                if (tileType <= 0.0f) continue;

                const Vector3& cubePos = level.cubePositions[idx];
                const Vector3& cubeSize = level.cubeSizes[idx];

                const float halfX = cubeSize.x * 0.5f;
                const float halfY = cubeSize.y * 0.5f;
                const float halfZ = cubeSize.z * 0.5f;

                const float minX = cubePos.x - halfX;
                const float maxX = cubePos.x + halfX;
                const float minY = cubePos.y - halfY;
                const float maxY = cubePos.y + halfY;
                const float minZ = cubePos.z - halfZ;
                const float maxZ = cubePos.z + halfZ;

                const BoundingBox cubeBox{ { minX, minY, minZ }, { maxX, maxY, maxZ } };
                const bool isWireZone = (tileType == 20.0f);
                const float effectiveRadius = isWireZone ? (radius + 16.0f) : radius;

                if (!CheckCollisionBoxSphere(cubeBox, pos, effectiveRadius)) {
                    continue;
                }

                if (IsSolidSurfaceTile(tileType)) {
                    if (!hasPrevVoxel || prevVoxelIdx != idx || prevTileType != tileType) {
                        hasPrevVoxel = true;
                        prevVoxelIdx = idx;
                        prevTileType = tileType;
                    }

                    const float closestX = ClampFloat(player.pos.x, minX, maxX);
                    const float closestY = ClampFloat(player.pos.y, minY, maxY);
                    const float closestZ = ClampFloat(player.pos.z, minZ, maxZ);

                    const float dx = player.pos.x - closestX;
                    const float dy = player.pos.y - closestY;
                    const float dz = player.pos.z - closestZ;
                    const float distSq = dx * dx + dy * dy + dz * dz;
                    const float effRadiusSq = effectiveRadius * effectiveRadius;

                    if (distSq < effRadiusSq) {
                        const bool overTopRim = (player.pos.x >= minX - rimPad) && (player.pos.x <= maxX + rimPad) &&
                                                (player.pos.z >= minZ - rimPad) && (player.pos.z <= maxZ + rimPad);
                        const bool nearTopLedge = overTopRim &&
                                                  (player.velocityY >= -50.0f) &&
                                                  (maxY - playerBottomY <= ledgeSnapTolerance) &&
                                                  (player.pos.y >= maxY - rimPad);

                        if (!isWireZone && nearTopLedge) {
                            continue;
                        }

                        if (distSq > 0.0001f * 0.0001f) {
                            const float dist = sqrtf(distSq);
                            const float ny = dy / dist;

                            if (fabsf(ny) < 0.7f) {
                                const float nx = dx / dist;
                                const float nz = dz / dist;
                                const float horizLenSq = nx * nx + nz * nz;

                                if (horizLenSq > 0.0001f * 0.0001f) {
                                    const float invHorizLen = 1.0f / sqrtf(horizLenSq);
                                    const float hnx = nx * invHorizLen;
                                    const float hnz = nz * invHorizLen;

                                    if (isWireZone) {
                                        const float depthIntoBox = radius - dist;
                                        if (depthIntoBox > 5.0f) {
                                            const float pushOut = depthIntoBox - 5.0f;
                                            player.pos.x += hnx * pushOut;
                                            player.pos.z += hnz * pushOut;
                                            if (hnx * player.velX < 0.0f) player.velX = 0.0f;
                                            if (hnz * player.velZ < 0.0f) player.velZ = 0.0f;
                                        }
                                    } else {
                                        const float penetration = radius - dist;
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
                            const float dLeft  = player.pos.x - minX;
                            const float dRight = maxX - player.pos.x;
                            const float dBack  = player.pos.z - minZ;
                            const float dFront = maxZ - player.pos.z;

                            float minDist = dLeft;
                            int axis = 0;
                            float push = -(dLeft + radius);

                            if (dRight < minDist) { minDist = dRight; axis = 0; push =  (dRight + radius); }
                            if (dBack  < minDist) { minDist = dBack;  axis = 2; push = -(dBack  + radius); }
                            if (dFront < minDist) { minDist = dFront; axis = 2; push =  (dFront + radius); }

                            const float appliedPush = isWireZone
                                ? ((fabsf(push) > 5.0f) ? ((push >= 0.0f ? 1.0f : -1.0f) * (fabsf(push) - 5.0f)) : 0.0f)
                                : push;

                            if (appliedPush != 0.0f) {
                                if (axis == 0) {
                                    player.pos.x += appliedPush;
                                    if (climbEquip) player.pos.y += appliedPush;
                                    player.velX = 0.0f;
                                } else {
                                    player.pos.z += appliedPush;
                                    player.velZ = 0.0f;
                                    if (climbEquip) player.pos.y += appliedPush;
                                }
                            }
                        }
                    }
                }

                if (tileType == 3.0f && spaceDown) {
                    pendingVerticalVelocity = -15.0f;
                    hasPendingVerticalVelocity = true;
                }

                if (tileType == 4.0f) {
                    RespawnPlayer(player, level);
                    ReloadEnemies(enemies, level);
                    return false;
                }

                if (tileType == gCollisionConfig.deactivatedCheckpointType) {
                    for (std::size_t i = 0; i < gridVoxelCount; ++i) {
                        if (level.tilemap_type[i] == gCollisionConfig.activatedCheckpointType) {
                            level.tilemap_type[i] = gCollisionConfig.deactivatedCheckpointType;
                            level.cubecollors[i].g = 100;
                            level.cubecollors[i].b = 200;
                            SyncMergedWireColorsForVoxel(level, i, level.cubecollors[i]);
                        }
                    }
                    level.tilemap_type[idx] = gCollisionConfig.activatedCheckpointType;
                    level.cubecollors[idx].g = 200;
                    level.cubecollors[idx].b = 100;
                    SyncMergedWireColorsForVoxel(level, idx, level.cubecollors[idx]);
                }
            }
        }
    }

    return true;
}