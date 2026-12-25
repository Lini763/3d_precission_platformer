#include "level.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace {

struct VoxVoxel {
    unsigned char x;
    unsigned char y;
    unsigned char z;
    unsigned char colorIndex;
};

float MapVoxelToTileType(Color c, unsigned char colorIndex) {
    if (c.a == 0) {
        return 0.0f;
    }

    if (c.r == 0 && c.g < 256 && c.g > 80 && c.b == 0) {
        return 1.0f;
    }

    if (c.r == 0 && c.g == 80 && c.b == 255) {
        return 2.0f;
    }

    if (c.r == 0 && c.g == 0 && c.b == 255) {
        return 3.0f;
    }

    if (c.r == 255 && c.g == 0 && c.b == 0) {
        return 4.0f;
    }

    if (c.r == 255 && c.g == 0 && c.b == 255) {
        return 5.0f;
    }

    if (c.r == 150 && c.g == 150 && c.b == 150) {
        return 6.0f;
    }

    if (c.r == 0 && c.g == 200 && c.b == 100) {
        return 7.0f; // activated checkpoint
    }

    if (c.r == 0 && c.g == 100 && c.b == 200) {
        return 8.0f; // deactivated checkpoint
    }
    if (c.r == 255 && c.g == 100 && c.b == 0) {
        return 9.0f;
    }
    if (c.r == 255 && c.g == 101 && c.b == 0) {
        return 10.0f;
    }
    if (c.r == 255 && c.g == 102 && c.b == 0) {
        return 11.0f;
    }
    if (c.r == 255 && c.g == 103 && c.b == 0) {
        return 12.0f;
    }
    if (c.r == 255 && c.g == 200 && c.b == 0) {
        return 13.0f;
    }
    if (c.r == 0 && c.g == 50 && c.b == 0) {
        return 20.0f;
    }
    if (c.r == 0 && c.g == 5 && c.b == 0) {
        return 21.0f;
    }
    if (c.r == 255 && c.g == 150 && c.b == 0) {
        return 31.0f;
    }
    if (c.r == 150 && c.g == 0 && c.b == 75) {
        return 101.0f;
    }
    if (c.r == 255 && c.g == 0 && c.b == 50) {
        return 102.0f;
    }
    if (c.r == 0 && c.g == 6 && c.b == 0) {
        return 22.0f;
    }
    if (c.r == 0 && c.g == 7 && c.b == 0) {
        return 24.0f;
    }

    return (colorIndex == 0) ? 0.0f : 1.0f;
}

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

void ClearLevel(Level& level) {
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

void InitFallbackLevel(Level& level) {
    ClearLevel(level);
    RebuildMergedWires(level);
}

} // namespace

bool LoadVoxIntoLevel(const char* path, Level& level) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::printf("[VOX] Failed to open: %s\n", path);
        return false;
    }

    char magic[4] = {};
    int version = 0;
    file.read(magic, 4);
    file.read(reinterpret_cast<char*>(&version), 4);
    if (std::strncmp(magic, "VOX ", 4) != 0) {
        std::printf("[VOX] Invalid header in: %s\n", path);
        return false;
    }

    ClearLevel(level);

    std::array<Color, 256> palette{};
    palette.fill({ 200, 200, 200, 255 });

    std::vector<VoxVoxel> voxels;

    while (file.peek() != EOF) {
        char chunkId[4] = {};
        int contentSize = 0;
        int childrenSize = 0;

        file.read(chunkId, 4);
        if (file.gcount() < 4) break;
        file.read(reinterpret_cast<char*>(&contentSize), 4);
        file.read(reinterpret_cast<char*>(&childrenSize), 4);

        if (std::strncmp(chunkId, "XYZI", 4) == 0 && contentSize >= 4) {
            unsigned int numVoxels = 0;
            file.read(reinterpret_cast<char*>(&numVoxels), 4);

            const std::streampos chunkStart = file.tellg() - static_cast<std::streamoff>(4);
            const unsigned int maxPossible =
                static_cast<unsigned int>((contentSize - 4) / static_cast<int>(sizeof(VoxVoxel)));

            if (numVoxels <= maxPossible) {
                voxels.resize(numVoxels);
                if (numVoxels > 0) {
                    file.read(reinterpret_cast<char*>(voxels.data()),
                              static_cast<std::streamsize>(numVoxels * sizeof(VoxVoxel)));
                }
            }
            file.seekg(chunkStart + static_cast<std::streamoff>(contentSize), std::ios::beg);
        } else if (std::strncmp(chunkId, "RGBA", 4) == 0 && contentSize >= 256 * 4) {
            const std::streampos chunkStart = file.tellg();
            std::array<unsigned char, 256 * 4> rawPalette{};
            file.read(reinterpret_cast<char*>(rawPalette.data()),
                      static_cast<std::streamsize>(rawPalette.size()));

            for (int i = 0; i < 255; ++i) {
                const size_t offset = static_cast<size_t>(i) * 4;
                unsigned char a = rawPalette[offset + 3];
                palette[i + 1] = {
                    rawPalette[offset + 0],
                    rawPalette[offset + 1],
                    rawPalette[offset + 2],
                    a == 0 ? static_cast<unsigned char>(255) : a
                };
            }
            file.seekg(chunkStart + static_cast<std::streamoff>(contentSize), std::ios::beg);
        } else if (contentSize > 0) {
            file.seekg(contentSize, std::ios::cur);
        }
    }

    int minX = 999999, maxX = -999999;
    int minY = 999999, maxY = -999999;
    int minZ = 999999, maxZ = -999999;
    int inBounds = 0;

    for (const auto& v : voxels) {
        const int gx = static_cast<int>(v.x);
        const int gy = static_cast<int>(v.z);
        const int gz = static_cast<int>(v.y);

        if (gx < minX) minX = gx; if (gx > maxX) maxX = gx;
        if (gy < minY) minY = gy; if (gy > maxY) maxY = gy;
        if (gz < minZ) minZ = gz; if (gz > maxZ) maxZ = gz;

        if (gx >= 0 && gx < gridSizeX &&
            gy >= 0 && gy < gridSizeY &&
            gz >= 0 && gz < gridSizeZ) {
            ++inBounds;
            const std::size_t idx = VoxelIndex(gx, gy, gz);
            const Color c = palette[v.colorIndex];
            const float tileType = MapVoxelToTileType(c, v.colorIndex);

            level.tilemap_type[idx] = tileType;
            level.cubecollors[idx]  = c;

            if (IsCheckpointType(tileType)) {
                level.cubeSizes[idx] = { 16.0f, 100.0f, 16.0f };
            } else {
                level.cubeSizes[idx] = { baseCubeSize, baseCubeSize, baseCubeSize };
            }
        }
    }

    RebuildMergedWires(level);

    std::printf("[VOX] path=%s total=%zu inBounds=%d boundsX=[%d..%d] Y=[%d..%d] Z=[%d..%d]\n",
                path, voxels.size(), inBounds, minX, maxX, minY, maxY, minZ, maxZ);

    return true;
}

void InitLevel(Level& level) {
    if (!LoadVoxIntoLevel("level5f.vox", level)) {
        InitFallbackLevel(level);
    }
}

void DrawLevel(const Level& level, const Model& cubeModel) {
    (void)cubeModel;

    for (const MergedBox& box : level.mergedWires) {
        DrawCubeV(box.center, box.size, box.color);
        DrawCubeWiresV(box.center, box.size, GRAY);
    }

    for (const MergedCylinder& cyl : level.mergedCylinders) {
        DrawCylinderEx(cyl.start, cyl.end, cyl.radiusBottom, cyl.radiusTop, 16, cyl.color);
        DrawCylinderWiresEx(cyl.start, cyl.end, cyl.radiusBottom, cyl.radiusTop, 16, GRAY);
    }
}