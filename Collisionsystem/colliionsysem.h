#pragma once

#include <cstddef>
#include <vector>

#include "camera/camera.h"
#include "levelsystem/level.h"
#include "player/player.h"
#include "shadowsystem/shadowsystem.h"
#include "enemysystem/emenysystem.h"

struct CollisionConfig {
    float activatedCheckpointType = 7.0f;
    float deactivatedCheckpointType = 8.0f;
    float checkpointRespawnLift = 4.0f;
    float shadowBaseY = 0.2f;
    float shadowLightOffsetFactor = 0.35f;
    float shadowHeightDivisor = 600.0f;
    float shadowMinRadiusScale = 0.55f;
    float shadowThickness = 0.4f;
    Color shadowColor = { 0, 0, 0, 150 };
    float cameraCollisionStep = 10.0f;
    float cameraCollisionRadius = 12.0f;
    float cameraCollisionCooldown = 0.15f;
};

// Modifiable at runtime from any file that includes this header.
inline CollisionConfig gCollisionConfig{};

struct CollisionGridBounds {
    int minGX = 0;
    int maxGX = 0;
    int minGY = 0;
    int maxGY = 0;
    int minGZ = 0;
    int maxGZ = 0;
};

int CollisionClampInt(int v, int lo, int hi);
bool IsSolidSurfaceTile(float tileType);
bool IsSlideSurfaceTile(float tileType);
bool CheckQuicksandCollision(Player& player, const Level& level, float dt);
void SyncMergedWireColorsForVoxel(Level& level, std::size_t voxelIdx, Color newColor);
CollisionGridBounds ComputePlayerCollisionBounds(const Player& player);

bool ResolveHorizontalPlayerCollisions(
    Player& player,
    Level& level,
    std::vector<Enemy>& enemies,
    const CollisionGridBounds& bounds,
    bool& hasPendingVerticalVelocity,
    float& pendingVerticalVelocity
);

bool ResolveVerticalPlayerCollisions(
    Player& player,
    Level& level,
    const CollisionGridBounds& bounds,
    bool& groundedOnSurface,
    float& groundedTileType
);

void ResolvePlayerLevelCollisions(Player& player, Level& level, std::vector<Enemy>& enemies, float dt);
void CoinCollision(Player& player, Level& level);
void ResolveCameraLevelCollisions(GameCamera& gameCamera, const Level& level, float dt);
void EnemyCollision(Player& player, const Level& level, std::vector<Enemy>& enemies);
void GravityZoneCollision(Player& player, const Level& level);