#include "levelsystem/level.h"

#include <algorithm>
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

    if (c.r == 0 && c.g > 80 && c.b == 0) {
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

bool IsCheckpointType(float tileType) {
    return tileType == 7.0f || tileType == 8.0f;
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
    if (!file || std::strncmp(magic, "VOX ", 4) != 0) {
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
        if (file.gcount() < 4 || !file.good()) break;
        file.read(reinterpret_cast<char*>(&contentSize), 4);
        file.read(reinterpret_cast<char*>(&childrenSize), 4);
        if (!file.good() || contentSize < 0 || childrenSize < 0) break;

        if (std::strncmp(chunkId, "XYZI", 4) == 0 && contentSize >= 4) {
            const std::streampos chunkStart = file.tellg();
            if (chunkStart == std::streampos(-1)) break;

            unsigned int numVoxels = 0;
            file.read(reinterpret_cast<char*>(&numVoxels), 4);

            const unsigned int maxPossible =
                static_cast<unsigned int>((contentSize - 4) / static_cast<int>(sizeof(VoxVoxel)));

            if (file.good() && numVoxels <= maxPossible) {
                voxels.resize(numVoxels);
                if (numVoxels > 0) {
                    file.read(reinterpret_cast<char*>(voxels.data()),
                              static_cast<std::streamsize>(numVoxels * sizeof(VoxVoxel)));
                    if (!file.good()) {
                        voxels.clear();
                        file.clear();
                    }
                }
            }
            file.clear();
            file.seekg(chunkStart + static_cast<std::streamoff>(contentSize), std::ios::beg);
            if (!file.good()) break;
        } else if (std::strncmp(chunkId, "RGBA", 4) == 0 && contentSize >= 256 * 4) {
            const std::streampos chunkStart = file.tellg();
            if (chunkStart == std::streampos(-1)) break;

            std::array<unsigned char, 256 * 4> rawPalette{};
            file.read(reinterpret_cast<char*>(rawPalette.data()),
                      static_cast<std::streamsize>(rawPalette.size()));

            if (file.good()) {
                for (int i = 0; i < 255; ++i) {
                    const size_t offset = static_cast<size_t>(i) * 4;
                    const unsigned char a = rawPalette[offset + 3];
                    palette[i + 1] = {
                        rawPalette[offset + 0],
                        rawPalette[offset + 1],
                        rawPalette[offset + 2],
                        a == 0 ? static_cast<unsigned char>(255) : a
                    };
                }
            }
            file.clear();
            file.seekg(chunkStart + static_cast<std::streamoff>(contentSize), std::ios::beg);
            if (!file.good()) break;
        } else if (contentSize > 0) {
            file.seekg(contentSize, std::ios::cur);
            if (!file.good()) break;
        }
    }

    if (voxels.empty()) {
        std::printf("[VOX] No voxels read from: %s\n", path);
        return false;
    }

    int minX = 999999, maxX = -999999;
    int minY = 999999, maxY = -999999;
    int minZ = 999999, maxZ = -999999;
    int inBounds = 0;

    for (const auto& v : voxels) {
        const int gx = static_cast<int>(v.x);
        const int gy = static_cast<int>(v.z);
        const int gz = static_cast<int>(v.y);

        minX = std::min(minX, gx);
        maxX = std::max(maxX, gx);
        minY = std::min(minY, gy);
        maxY = std::max(maxY, gy);
        minZ = std::min(minZ, gz);
        maxZ = std::max(maxZ, gz);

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

    level.gravityZoneIndices.clear();
    for (std::size_t i = 0; i < level.tilemap_type.size(); ++i) {
        if (level.tilemap_type[i] == 24.0f) {
            level.gravityZoneIndices.push_back(i);
        }
    }

    std::printf("[VOX] path=%s total=%zu inBounds=%d boundsX=[%d..%d] Y=[%d..%d] Z=[%d..%d]\n",
                path, voxels.size(), inBounds, minX, maxX, minY, maxY, minZ, maxZ);

    return inBounds > 0;
}
