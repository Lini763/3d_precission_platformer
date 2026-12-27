#include "shadowsystem/shadowsystem.h"
#include "Collisionsystem/colliionsysem.h"

#include <cmath>
#include <cstddef>

namespace {

int ClampInt(int v, int lo, int hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

} // namespace

ShadowData ComputePlayerShadow(const Player& player, const Level& level) {
    float shadowY = gCollisionConfig.shadowBaseY;
    bool foundSurface = false;

    if (level.tilemap_type.size() != gridVoxelCount) {
        ShadowData fallback{};
        fallback.x = player.pos.x;
        fallback.y = shadowY;
        fallback.z = player.pos.z;
        fallback.radius = player.radius;
        return fallback;
    }

    const int minGX = ClampInt(static_cast<int>(std::floor((player.pos.x - tileSpacing) / tileSpacing)), 0, gridSizeX - 1);
    const int maxGX = ClampInt(static_cast<int>(std::floor((player.pos.x + tileSpacing) / tileSpacing)), 0, gridSizeX - 1);
    const int minGZ = ClampInt(static_cast<int>(std::floor((player.pos.z - tileSpacing) / tileSpacing)), 0, gridSizeZ - 1);
    const int maxGZ = ClampInt(static_cast<int>(std::floor((player.pos.z + tileSpacing) / tileSpacing)), 0, gridSizeZ - 1);

    for (int x = minGX; x <= maxGX; ++x) {
        for (int y = 0; y < gridSizeY; ++y) {
            for (int z = minGZ; z <= maxGZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                if (level.tilemap_type[idx] <= 0.0f) continue;

                const Vector3& pos = level.cubePositions[idx];
                const Vector3& size = level.cubeSizes[idx];

                const float halfX = size.x * 0.5f;
                const float halfY = size.y * 0.5f;
                const float halfZ = size.z * 0.5f;

                const bool insideXZ = (player.pos.x >= pos.x - halfX) &&
                                      (player.pos.x <= pos.x + halfX) &&
                                      (player.pos.z >= pos.z - halfZ) &&
                                      (player.pos.z <= pos.z + halfZ);

                const float topY = pos.y + halfY;
                if (insideXZ && topY <= player.pos.y + 0.1f) {
                    if (!foundSurface || topY + gCollisionConfig.shadowBaseY > shadowY) {
                        shadowY = topY + gCollisionConfig.shadowBaseY;
                        foundSurface = true;
                    }
                }
            }
        }
    }

    float heightAboveShadow = player.pos.y - shadowY;
    if (heightAboveShadow < 0.0f) heightAboveShadow = 0.0f;

    ShadowData shadow{};
    shadow.x = player.pos.x - heightAboveShadow * gCollisionConfig.shadowLightOffsetFactor;
    shadow.y = shadowY;
    shadow.z = player.pos.z - heightAboveShadow * gCollisionConfig.shadowLightOffsetFactor;
    shadow.radius = player.radius * (1.15f - fminf(heightAboveShadow / gCollisionConfig.shadowHeightDivisor, gCollisionConfig.shadowMinRadiusScale));
    return shadow;
}

void DrawPlayerShadow(const ShadowData& shadow) {
    DrawCylinder(
        Vector3{ shadow.x, shadow.y, shadow.z },
        shadow.radius,
        shadow.radius,
        gCollisionConfig.shadowThickness,
        24,
        gCollisionConfig.shadowColor
    );
}