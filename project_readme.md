# 3D Precision Platformer

A 3D voxel-based precision platformer built with **C++17** and **Raylib**. Levels are authored directly in **MagicaVoxel** (`.vox`) and loaded into a flat 1D voxel grid (`tilemap_type`, `cubePositions`, `cubeSizes`, `cubecollors`).

---

## Quick Start (Build & Run)

### Dependencies
- C++17 compiler (e.g., MSYS2 / MinGW-w64)
- Raylib (`-lraylib -lopengl32 -lgdi32 -lwinmm`)

### Build Script (MSYS2)
From your project folder:
```bash
chmod +x build_and_run.sh
./build_and_run.sh
```
The script auto-discovers `.cpp` files in the root folder and compiles `main.exe` with:
```bash
g++ -std=c++17 -O2 -Wall -Wextra "${SRCS[@]}" -o main.exe -I. -I/mingw64/include -L/mingw64/lib -lraylib -lopengl32 -lgdi32 -lwinmm
```

---

## Voxel Color → Tile Type (`float`) Reference

Colors are read from the `.vox` `RGBA` palette and mapped in `MapVoxelToTileType` (`level_vox.cpp`).

| `float` | RGB (`r, g, b`) | Solid? | Slide? | Behavior / Role |
| :---: | :---: | :---: | :---: | :--- |
| `0.0f` | `a == 0` (or `colorIndex == 0` fallback) | No | No | Empty / air |
| `1.0f` | `0, 81..255, 0` (or non-zero fallback) | Yes | Yes | Normal solid block (e.g. grass/floor) |
| `2.0f` | `0, 80, 255` | Yes | Yes | Ice / low-friction slide surface |
| `3.0f` | `0, 0, 255` | No | No | Jump / boost / translucent field |
| `4.0f` | `255, 0, 0` | No | No | Hazard / lava (triggers respawn) |
| `5.0f` | `255, 0, 255` | Yes | Yes | Special / reverse-slide surface |
| `6.0f` | `150, 150, 150` | Yes | No | Grey solid block (stone/wall) Fall-Damage |
| `7.0f` | `0, 200, 100` | No | No | Activated checkpoint (`16 x 100 x 16` box) |
| `8.0f` | `0, 100, 200` | No | No | Deactivated checkpoint (`16 x 100 x 16` box) |
| `9.0f` | `255, 100, 0` | No | No | Orange variant (custom/TBD) PowerUp |
| `10.0f` | `255, 101, 0` | No | No | Orange variant (custom/TBD) PowerUp |
| `11.0f` | `255, 102, 0` | No | No | Orange variant (custom/TBD) PowerUp |
| `12.0f` | `255, 103, 0` | No | No | Orange variant (custom/TBD) PowerUp |
| `13.0f` | `255, 200, 0` | No | No | **Quicksand** (`inquicksand = true`, slow sink, `SPACE` jump = `quicksandjump`) |
| `20.0f` | `0, 50, 0` | Yes | Yes | Dark green solid/slide surface |
| `21.0f` | `0, 5, 0` | Yes | Yes | Hidden collider (skipped in rendering & camera collision) |
| `22.0f` | `0, 6, 0` | No | No | Enemy-only collider |
| `24.0f` | `0, 7, 0` | No | No | **Gravity zone** (tracked in `level.gravityZoneIndices`, sets `player.gravity[1] = 12000.0f`) |
| `31.0f` | `255, 150, 0` | No | No | Cylinder / coin (`level.mergedCylinders`) |
| `101.0f` | `150, 0, 75` | No | No | Enemy spawn marker (`level.enemySpawns`) |
| `102.0f` | `255, 0, 50` | No | No | Jumper / enemy spawn marker (`level.jumperSpawns`) |

> **Note:** Check `c.g < 256` in `MapVoxelToTileType`—since `unsigned char` is always `0..255`, any green `(0, 81..255, 0)` maps to `1.0f`.

---

## How to Build Levels

1. **Paint in MagicaVoxel:** Use the exact RGB values from the table above.
2. **Coordinate System:** MagicaVoxel is **Z-up**; `LoadVoxIntoLevel` automatically swaps axes to Raylib **Y-up**:
   - `gx = v.x`, `gy = v.z`, `gz = v.y`
3. **Bounds:** Keep voxels within `[0..gridSizeX)`, `[0..gridSizeY)`, `[0..gridSizeZ)`. Out-of-bounds voxels are skipped.
4. **Save & Check Console:** Save as `.vox` where the loader expects it and watch the startup log:
   ```text
   [VOX] path=... total=... inBounds=... boundsX=[..] Y=[..] Z=[..]
   ```
   Verify `inBounds` matches `total` so nothing is clipped.
5. **Checkpoints & Gravity Zones:**
   - Place `8.0f` (deactivated) or `7.0f` (activated) voxels for checkpoints; they automatically get `16 x 100 x 16` bounds.
   - `24.0f` voxels are automatically cached into `level.gravityZoneIndices` on load.

---

## Where Key Functions Live

### `level_vox.cpp` (Voxel Loading & Reset)
- `MapVoxelToTileType` — converts `.vox` RGBA color / palette index to `float` tile type.
- `IsCheckpointType` — returns `true` for `7.0f` and `8.0f`.
- `EnsureVoxelCapacity` / `ClearLevel` — resizes and resets flat voxel arrays and special lists (`mergedWires`, `hiddenColliders`, `enemyOnlyColliders`, `enemySpawns`, `jumperSpawns`, `gravityZoneIndices`).
- `LoadVoxIntoLevel` — parses `.vox` binary (`XYZI` & `RGBA` chunks), swaps axes, populates the grid, and caches `gravityZoneIndices`.

### `extracollisionsystem.cpp` (Collision & Triggers)
- `IsSolidSurfaceTile` / `IsSlideSurfaceTile` — defines which tile types block/slide the player.
- `ComputePlayerCollisionBounds` — computes the clamped local voxel grid box around the player.
- `CheckQuicksandCollision` — handles `13.0f` overlap, `player.inquicksand`, sinking damping, and `KEY_SPACE` escape jump.
- `CoinCollision` — checks `level.mergedCylinders` overlap and increments `player.coins`.
- `GravityZoneCollision` — checks cached `level.gravityZoneIndices` (`24.0f`) and sets `player.gravity[1]`.
- `EnemyCollision` — sphere-vs-sphere check against living enemies; triggers `RespawnPlayer` + `ReloadEnemies`.
- `ResolvePlayerLevelCollisions` — orchestrates coin, quicksand, gravity zone, horizontal/vertical collision, equipment lift, surface properties, and `y <= 0` respawn.
- `ResolveCameraLevelCollisions` — pulls camera offset inward when colliding with solid non-`21.0f` voxels.
- `SyncMergedWireColorsForVoxel` — updates matching `mergedWires` box color when a voxel changes state (e.g., checkpoint activation).

### Other Project Files
- `level.h` — `Level` struct, `gridSize*`, `tileSpacing`, `VoxelIndex`.
- `player.h` / `player.cpp` — `Player` state, movement, `RespawnPlayer`.
- `physicsystem.cpp` — `ApplySurfaceProperties`, `ApplyEquipmentLiftPhysics`.
- `emenysystem.cpp` — enemy AI and `ReloadEnemies`.
- `main.cpp` — window/camera setup and frame loop.