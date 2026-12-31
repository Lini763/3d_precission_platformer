#pragma once

#include "raylib.h"
#include "2d_surface/2d_surface.h"
#include <cstddef>
#include <vector>

// Forward-declare Player to avoid circular includes with physicsystem.h.
struct Player;

constexpr int gridSizeX = 256;
constexpr int gridSizeY = 256;
constexpr int gridSizeZ = 256;
constexpr std::size_t gridVoxelCount =
    static_cast<std::size_t>(gridSizeX) * gridSizeY * gridSizeZ;

constexpr float tileSpacing = 64.0f;
constexpr float baseCubeSize = 64.0f;

struct SurfaceImageInstance {
    std::size_t voxelIndex = 0;
    int gx = 0;
    int gy = 0;
    int gz = 0;
    float tileType = 0.0f;
    SurfaceSide side = SurfaceSide::PosY;
    Vector3 position{};
    Vector3 size{};
    Color color{};
    SurfaceKind surfaceKind = SurfaceKind::Stone;
};

struct MergedBox {
    Vector3 center{};
    Vector3 size{};
    Color color{};
};

struct MergedCylinder {
    Vector3 start{};
    Vector3 end{};
    float radiusTop = 0.5f;
    float radiusBottom = 0.5f;
    Color color{};
    float tileType = 31.0f;
};

struct Level {
    std::vector<MergedBox> hiddenColliders{};        // type 21: collision only, not rendered
    std::vector<MergedBox> enemyOnlyColliders{};     // type 22: enemy-only collision, not rendered
    std::vector<MergedBox> enemySpawns{};            // type 101: enemy spawn markers/boxes
    std::vector<MergedBox> jumperSpawns{};           // type 102: jumper spawn markers/boxes
    std::vector<float> tilemap_type{};
    std::vector<Vector3> cubePositions{};
    std::vector<Vector3> cubeSizes{};
    std::vector<Color> cubecollors{};
    std::vector<MergedBox> mergedWires{};
    std::vector<MergedCylinder> mergedCylinders{};   // type 31: cylinder rendering/data
    std::vector<std::size_t> gravityZoneIndices{};   // tileType == 24.0f
    std::vector<SurfaceImageInstance> surfaceImages{}; // exposed tile surfaces built before merge
};

inline std::size_t VoxelIndex(int x, int y, int z) {
    return (static_cast<std::size_t>(x) * gridSizeY + static_cast<std::size_t>(y)) * gridSizeZ +
           static_cast<std::size_t>(z);
}

// level_vox.cpp
bool LoadVoxIntoLevel(const char* path, Level& level);

// level_build.cpp
void InitLevel(Level& level);
void RebuildMergedWires(Level& level);

// level_draw.cpp
void DrawLevel(const Level& level, const Model& cubeModel);
void DrawVoxelCubes(const Level& level);
