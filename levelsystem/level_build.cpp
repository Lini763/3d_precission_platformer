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

bool IsFaceOccluder(float tileType) {
    return tileType > 0.0f && tileType != 21.0f && tileType != 22.0f;
}

bool HasSolidNeighbor(const Level& level, int x, int y, int z, int dx, int dy, int dz) {
    const int nx = x + dx;
    const int ny = y + dy;
    const int nz = z + dz;
    if (nx < 0 || nx >= gridSizeX ||
        ny < 0 || ny >= gridSizeY ||
        nz < 0 || nz >= gridSizeZ) {
        return false;
    }
    return IsFaceOccluder(level.tilemap_type[VoxelIndex(nx, ny, nz)]);
}

// Which picture each tile type gets. Returns false for types without one.
bool SurfaceKindForType(float type, SurfaceKind& kind) {
    if (type == 1.0f) kind = SurfaceKind::Grass;
    else if (type == 2.0f) kind = SurfaceKind::Quick;
    else if (type == 3.0f) kind = SurfaceKind::Ice;
    else if (type == 4.0f) kind = SurfaceKind::Lava;
    else if (type == 5.0f) kind = SurfaceKind::PurpleIce;
    else if (type == 6.0f) kind = SurfaceKind::Stone;
    else return false;
    return true;
}

SurfaceImageInstance MakeSurfaceImage(
    const Level& level,
    std::size_t idx,
    int x,
    int y,
    int z,
    float tileType,
    SurfaceSide side,
    float offsetBeyondSurface = 1.0f
) {
    const Vector3 pos = level.cubePositions[idx];
    const Vector3 size = level.cubeSizes[idx];

    SurfaceImageInstance img{};
    img.voxelIndex = idx;
    img.gx = x;
    img.gy = y;
    img.gz = z;
    img.tileType = tileType;
    img.side = side;
    img.color = level.cubecollors[idx];
    SurfaceKindForType(tileType, img.surfaceKind);
    img.size = size;
    img.position = pos;

    switch (side) {
        case SurfaceSide::PosY:
            img.position.y += size.y * 0.5f + offsetBeyondSurface;
            break;
        case SurfaceSide::NegY:
            img.position.y -= size.y * 0.5f + offsetBeyondSurface;
            break;
        case SurfaceSide::PosX:
            img.position.x += size.x * 0.5f + offsetBeyondSurface;
            break;
        case SurfaceSide::NegX:
            img.position.x -= size.x * 0.5f + offsetBeyondSurface;
            break;
        case SurfaceSide::PosZ:
            img.position.z += size.z * 0.5f + offsetBeyondSurface;
            break;
        case SurfaceSide::NegZ:
            img.position.z -= size.z * 0.5f + offsetBeyondSurface;
            break;
    }

    return img;
}

void BuildExposedSurfaceImagesBeforeMerge(Level& level) {
    level.surfaceImages.clear();

    for (int x = 0; x < gridSizeX; ++x) {
        for (int y = 0; y < gridSizeY; ++y) {
            for (int z = 0; z < gridSizeZ; ++z) {
                const std::size_t idx = VoxelIndex(x, y, z);
                const float type = level.tilemap_type[idx];
                SurfaceKind kind;
                if (!SurfaceKindForType(type, kind)) continue;

                // Unknown colors also load as type 1, so only real green gets grass.
                const Color c = level.cubecollors[idx];
                if (type == 1.0f && !(c.r == 0 && c.g > 80 && c.b == 0)) continue;

                if (!HasSolidNeighbor(level, x, y, z,  1,  0,  0)) {
                    level.surfaceImages.push_back(MakeSurfaceImage(level, idx, x, y, z, type, SurfaceSide::PosX));
                }
                if (!HasSolidNeighbor(level, x, y, z, -1,  0,  0)) {
                    level.surfaceImages.push_back(MakeSurfaceImage(level, idx, x, y, z, type, SurfaceSide::NegX));
                }
                if (!HasSolidNeighbor(level, x, y, z,  0,  1,  0)) {
                    level.surfaceImages.push_back(MakeSurfaceImage(level, idx, x, y, z, type, SurfaceSide::PosY));
                }
                if (!HasSolidNeighbor(level, x, y, z,  0, -1,  0)) {
                    level.surfaceImages.push_back(MakeSurfaceImage(level, idx, x, y, z, type, SurfaceSide::NegY));
                }
                if (!HasSolidNeighbor(level, x, y, z,  0,  0,  1)) {
                    level.surfaceImages.push_back(MakeSurfaceImage(level, idx, x, y, z, type, SurfaceSide::PosZ));
                }
                if (!HasSolidNeighbor(level, x, y, z,  0,  0, -1)) {
                    level.surfaceImages.push_back(MakeSurfaceImage(level, idx, x, y, z, type, SurfaceSide::NegZ));
                }
            }
        }
    }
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
    level.mergedCylinders.clear();
    level.hiddenColliders.clear();
    level.enemyOnlyColliders.clear();
    level.enemySpawns.clear();
    level.jumperSpawns.clear();
    level.gravityZoneIndices.clear();
    level.surfaceImages.clear();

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

    // Build a visible starter floor so fallback mode still renders cubes.
    const int floorY = 0;
    const int minX = gridSizeX / 2 - 4;
    const int maxX = gridSizeX / 2 + 4;
    const int minZ = gridSizeZ / 2 - 4;
    const int maxZ = gridSizeZ / 2 + 4;

    for (int x = minX; x <= maxX; ++x) {
        for (int z = minZ; z <= maxZ; ++z) {
            if (x < 0 || x >= gridSizeX || z < 0 || z >= gridSizeZ) continue;
            const std::size_t idx = VoxelIndex(x, floorY, z);
            level.tilemap_type[idx] = 6.0f;
            level.cubecollors[idx] = LIGHTGRAY;
        }
    }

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

    // Build single surface image objects before merging, only on sides with no solid neighbor.
    BuildExposedSurfaceImagesBeforeMerge(level);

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
        TraceLog(LOG_WARNING, "[LEVEL] Failed to load levels/level35f.vox; using fallback floor");
        InitFallbackLevel(level);
        return;
    }

    RebuildMergedWires(level);
    TraceLog(LOG_INFO, "[LEVEL] Loaded mergedWires=%zu surfaceImages=%zu",
             level.mergedWires.size(), level.surfaceImages.size());
}
