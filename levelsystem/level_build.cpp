#include "level.h"

#include <cstddef>
#include <vector>

namespace {

bool SameColor(Color a, Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

bool IsCheckpointType(float tileType) {
    return tileType == 7.0f || tileType == 8.0f;
}

MergedBox BuildMergedBox(const Level& level, int minX, int minY, int minZ, int maxX, int maxY, int maxZ, Color color) {
    const Vector3& minPos  = level.cubePositions[VoxelIndex(minX, minY, minZ)];
    const Vector3& maxPos  = level.cubePositions[VoxelIndex(maxX, maxY, maxZ)];
    const Vector3& minSize = level.cubeSizes[VoxelIndex(minX, minY, minZ)];
    const Vector3& maxSize = level.cubeSizes[VoxelIndex(maxX, maxY, maxZ)];

    const Vector3 boxMin{
        minPos.x - minSize.x * 0.5f,
        minPos.y - minSize.y * 0.5f,
        minPos.z - minSize.z * 0.5f
    };
    const Vector3 boxMax{
        maxPos.x + maxSize.x * 0.5f,
        maxPos.y + maxSize.y * 0.5f,
        maxPos.z + maxSize.z * 0.5f
    };

    MergedBox box;
    box.size = {
        boxMax.x - boxMin.x,
        boxMax.y - boxMin.y,
        boxMax.z - boxMin.z
    };
    box.center = {
        (boxMin.x + boxMax.x) * 0.5f,
        (boxMin.y + boxMax.y) * 0.5f,
        (boxMin.z + boxMax.z) * 0.5f
    };
    box.color = color;
    return box;
}

void EnsureVoxelCapacity(Level& level) {
    if (level.tilemap_type.size() != gridVoxelCount)  level.tilemap_type.resize(gridVoxelCount, 0.0f);
    if (level.cubecollors.size() != gridVoxelCount)   level.cubecollors.resize(gridVoxelCount, { 0, 0, 0, 0 });
    if (level.cubePositions.size() != gridVoxelCount) level.cubePositions.resize(gridVoxelCount, { 0.0f, 0.0f, 0.0f });
    if (level.cubeSizes.size() != gridVoxelCount)     level.cubeSizes.resize(gridVoxelCount, { baseCubeSize, baseCubeSize, baseCubeSize });
}

void ClearLevelForFallback(Level& level) {
    EnsureVoxelCapacity(level);
    level.mergedWires.clear();
    level.hiddenColliders.clear();
    level.enemyOnlyColliders.clear();
    level.enemySpawns.clear();
    level.jumperSpawns.clear();
    level.gravityZoneIndices.clear();

    for (int x = 0; x < gridSizeX; ++x) {
        for (int y = 0; y < gridSizeY; ++y) {
            for (int z = 0; z < gridSizeZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                level.tilemap_type[idx] = 0.0f;
                level.cubecollors[idx] = { 0, 0, 0, 0 };
                level.cubePositions[idx] = {
                    tileSpacing * static_cast<float>(x),
                    tileSpacing * static_cast<float>(y),
                    tileSpacing * static_cast<float>(z)
                };
                level.cubeSizes[idx] = { baseCubeSize, baseCubeSize, baseCubeSize };
            }
        }
    }
}

void InitFallbackLevel(Level& level) {
    ClearLevelForFallback(level);
    RebuildMergedWires(level);
}

} // namespace

void RebuildMergedWires(Level& level) {
    EnsureVoxelCapacity(level);
    level.mergedWires.clear();
    level.mergedCylinders.clear();
    level.hiddenColliders.clear();
    level.enemyOnlyColliders.clear();
    level.enemySpawns.clear();
    level.jumperSpawns.clear();

    std::vector<unsigned char> visited(gridVoxelCount, 0);

    for (int x = 0; x < gridSizeX; ++x) {
        for (int y = 0; y < gridSizeY; ++y) {
            for (int z = 0; z < gridSizeZ; ++z) {
                const std::size_t startIdx = VoxelIndex(x, y, z);
                if (visited[startIdx]) continue;

                const float type = level.tilemap_type[startIdx];
                if (type <= 0.0f) continue;

                const bool isHiddenCollider  = (type == 21.0f);
                const bool isHiddenCollider2 = (type == 22.0f);
                const bool isCylinder        = (type == 31.0f);
                const bool isEnemy           = (type == 101.0f);
                const bool isJumper          = (type == 102.0f);
                const bool isUnmergedSpecial = isHiddenCollider2 || isEnemy || isJumper || IsCheckpointType(type);
                const Color color = level.cubecollors[startIdx];

                if (isCylinder) {
                    visited[startIdx] = 1;

                    const Vector3& pos = level.cubePositions[startIdx];
                    const Vector3& size = level.cubeSizes[startIdx];
                    const float radius = (size.x < size.z ? size.x : size.z) * 0.5f;

                    // 90° rotation (axis along X instead of Y) + 5x flatter thickness
                    const float flatHalfThickness = (size.y * 0.5f) / 5.0f;

                    MergedCylinder cyl{};
                    cyl.start = { pos.x - flatHalfThickness, pos.y, pos.z };
                    cyl.end   = { pos.x + flatHalfThickness, pos.y, pos.z };
                    cyl.radiusBottom = radius;
                    cyl.radiusTop    = radius;
                    cyl.color = color;
                    cyl.tileType = type;

                    level.mergedCylinders.push_back(cyl);
                    continue;
                }

                int maxX = x;
                int maxY = y;
                int maxZ = z;

                // Keep checkpoints, type 22 (enemy-only colliders), and type 101/102 (enemies) unmerged.
                if (!isUnmergedSpecial) {
                    auto canMerge = [&](std::size_t nIdx, float nType) {
                        if (visited[nIdx] ||
                            nType != type ||
                            nType == 22.0f ||
                            nType == 31.0f ||
                            nType == 101.0f ||
                            nType == 102.0f ||
                            IsCheckpointType(nType)) {
                            return false;
                        }
                        if (!isHiddenCollider && !SameColor(level.cubecollors[nIdx], color)) {
                            return false;
                        }
                        return true;
                    };

                    while (maxX + 1 < gridSizeX) {
                        const std::size_t nIdx = VoxelIndex(maxX + 1, y, z);
                        if (!canMerge(nIdx, level.tilemap_type[nIdx])) break;
                        ++maxX;
                    }

                    while (maxY + 1 < gridSizeY) {
                        bool rowOk = true;
                        for (int ix = x; ix <= maxX; ++ix) {
                            const std::size_t nIdx = VoxelIndex(ix, maxY + 1, z);
                            if (!canMerge(nIdx, level.tilemap_type[nIdx])) {
                                rowOk = false;
                                break;
                            }
                        }
                        if (!rowOk) break;
                        ++maxY;
                    }

                    while (maxZ + 1 < gridSizeZ) {
                        bool slabOk = true;
                        for (int ix = x; ix <= maxX && slabOk; ++ix) {
                            for (int iy = y; iy <= maxY; ++iy) {
                                const std::size_t nIdx = VoxelIndex(ix, iy, maxZ + 1);
                                if (!canMerge(nIdx, level.tilemap_type[nIdx])) {
                                    slabOk = false;
                                    break;
                                }
                            }
                        }
                        if (!slabOk) break;
                        ++maxZ;
                    }
                }

                for (int ix = x; ix <= maxX; ++ix) {
                    for (int iy = y; iy <= maxY; ++iy) {
                        for (int iz = z; iz <= maxZ; ++iz) {
                            visited[VoxelIndex(ix, iy, iz)] = 1;
                        }
                    }
                }

                MergedBox box = BuildMergedBox(level, x, y, z, maxX, maxY, maxZ, color);
                if (isHiddenCollider) {
                    level.hiddenColliders.push_back(box);
                } else if (isHiddenCollider2) {
                    level.enemyOnlyColliders.push_back(box);
                } else if (isEnemy) {
                    level.enemySpawns.push_back(box);
                } else if (isJumper) {
                    level.jumperSpawns.push_back(box);
                } else {
                    level.mergedWires.push_back(box);
                }
            }
        }
    }
}

void InitLevel(Level& level) {
    if (!LoadVoxIntoLevel("levels/level35f.vox", level)) {
        InitFallbackLevel(level);
        return;
    }
    RebuildMergedWires(level);
}