#include "level.h"
#include <algorithm>

void DrawVoxelCubes(const Level& level) {
    if (level.cubePositions.empty() || level.cubeSizes.empty()) {
        return;
    }

    const std::size_t count = std::min(level.cubePositions.size(), level.cubeSizes.size());
    const bool hasTileTypes = !level.tilemap_type.empty();

    for (std::size_t idx = 0; idx < count; ++idx) {
        const Vector3 size = level.cubeSizes[idx];
        if (size.x <= 0.0f || size.y <= 0.0f || size.z <= 0.0f) continue;

        if (hasTileTypes && idx < level.tilemap_type.size() && level.tilemap_type[idx] <= 0.0f) {
            continue;
        }

        Color tint = RAYWHITE;
        if (hasTileTypes && idx < level.tilemap_type.size()) {
            const float t = level.tilemap_type[idx];
            if (t == 6.0f) tint = PURPLE;
            else if (t > 1.0f) tint = LIGHTGRAY;
        }

        DrawCubeV(level.cubePositions[idx], size, tint);
    }
}

void DrawLevel(const Level& level, const Model& cubeModel) {
    const bool validModel = (cubeModel.meshCount > 0 && cubeModel.materials != nullptr && cubeModel.materialCount > 0);
    const Vector3 upAxis = { 0.0f, 1.0f, 0.0f };

    for (const MergedBox& box : level.mergedWires) {
        if (box.size.x <= 0.0f || box.size.y <= 0.0f || box.size.z <= 0.0f) continue;

        if (validModel) {
            DrawModelEx(cubeModel, box.center, upAxis, 0.0f, box.size, box.color);
        } else {
            DrawCubeV(box.center, box.size, box.color);
        }
        DrawCubeWiresV(box.center, box.size, GRAY);
    }

    for (const MergedCylinder& cyl : level.mergedCylinders) {
        DrawCylinderEx(cyl.start, cyl.end, cyl.radiusBottom, cyl.radiusTop, 16, cyl.color);
        DrawCylinderWiresEx(cyl.start, cyl.end, cyl.radiusBottom, cyl.radiusTop, 16, GRAY);
    }

    DrawVoxelCubes(level);
}
