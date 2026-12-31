#pragma once

#include "raylib.h"

enum class SurfaceKind {
    PurpleIce,
    Stone,
    Lava,
    Quick,
    Grass,
    Ice
};

enum class SurfaceSide {
    PosX,
    NegX,
    PosY,
    NegY,
    PosZ,
    NegZ
};

struct SurfaceSet2D {
    Texture2D purpleIce{};
    Texture2D stone{};
    Texture2D lava{};
    Texture2D quick{};
    Texture2D grass{};
    Texture2D sice{};
    bool loaded = false;
};

bool InitSurfaceSet2D(SurfaceSet2D& surfaces, const char* picturesDir = "pictures");
void ShutdownSurfaceSet2D(SurfaceSet2D& surfaces);

const Texture2D* GetSurfaceTexture(const SurfaceSet2D& surfaces, SurfaceKind kind);

void DrawSurfaceAt(const SurfaceSet2D& surfaces, SurfaceKind kind, Vector2 position, Color tint = WHITE);
void DrawSurfaceRect(
    const SurfaceSet2D& surfaces,
    SurfaceKind kind,
    Rectangle source,
    Rectangle dest,
    Vector2 origin = { 0.0f, 0.0f },
    float rotation = 0.0f,
    Color tint = WHITE
);

bool DrawSurfaceForTileType(
    const SurfaceSet2D& surfaces,
    float tileType,
    Vector3 cubeCenter,
    Vector3 cubeSize,
    SurfaceKind chosenPicture = SurfaceKind::PurpleIce,
    float extraOffset = 1.0f,
    Color tint = WHITE
);

// Draws one textured face. faceCenter is the middle of the face, already offset from the voxel.
void DrawSurfaceFace(
    const SurfaceSet2D& surfaces,
    SurfaceKind kind,
    SurfaceSide side,
    Vector3 faceCenter,
    Vector3 cubeSize,
    Color tint = WHITE
);