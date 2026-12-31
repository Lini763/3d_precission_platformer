#include "2d_surface/2d_surface.h"

#include "rlgl.h"

#include <cmath>
#include <string>

namespace {
constexpr float kTileType6 = 6.0f;
constexpr float kSurfaceEpsilon = 0.001f;

bool IsValidTexture(const Texture2D& tex) {
    return tex.id != 0;
}

std::string JoinPath(const char* dir, const char* file) {
    if (!dir || dir[0] == '\0') return file;
    std::string base(dir);
    char last = base.back();
    if (last != '/' && last != '\\') {
        base.push_back('/');
    }
    base += file;
    return base;
}

void DrawTexturedTopQuad(Texture2D tex, Vector3 center, Vector3 size, float offsetAboveSurface, Color tint) {
    const float halfX = size.x * 0.5f;
    const float halfZ = size.z * 0.5f;
    const float y = center.y + size.y * 0.5f + offsetAboveSurface;

    const float x0 = center.x - halfX;
    const float x1 = center.x + halfX;
    const float z0 = center.z - halfZ;
    const float z1 = center.z + halfZ;

    rlSetTexture(tex.id);
    rlBegin(RL_QUADS);
        rlColor4ub(tint.r, tint.g, tint.b, tint.a);
        rlNormal3f(0.0f, 1.0f, 0.0f);

        rlTexCoord2f(0.0f, 0.0f);
        rlVertex3f(x0, y, z1);

        rlTexCoord2f(1.0f, 0.0f);
        rlVertex3f(x1, y, z1);

        rlTexCoord2f(1.0f, 1.0f);
        rlVertex3f(x1, y, z0);

        rlTexCoord2f(0.0f, 1.0f);
        rlVertex3f(x0, y, z0);
    rlEnd();
    rlSetTexture(0);
}
} // namespace

bool InitSurfaceSet2D(SurfaceSet2D& surfaces, const char* picturesDir) {
    ShutdownSurfaceSet2D(surfaces);

    const auto load = [&](const char* file) {
        return LoadTexture(JoinPath(picturesDir, file).c_str());
    };
    surfaces.purpleIce = load("purple_ice.png");
    surfaces.stone = load("stone.png");
    surfaces.lava = load("lava.png");
    surfaces.quick = load("quick.png");
    surfaces.grass = load("grass.png");
    surfaces.sice = load("ice.png");

    // A missing picture only hides its own blocks, not all of them.
    surfaces.loaded = IsValidTexture(surfaces.purpleIce) || IsValidTexture(surfaces.stone) ||
                      IsValidTexture(surfaces.lava) || IsValidTexture(surfaces.quick) ||
                      IsValidTexture(surfaces.grass) || IsValidTexture(surfaces.sice);
    return surfaces.loaded;
}

void ShutdownSurfaceSet2D(SurfaceSet2D& surfaces) {
    for (Texture2D* tex : { &surfaces.purpleIce, &surfaces.stone, &surfaces.lava,
                            &surfaces.quick, &surfaces.grass, &surfaces.sice }) {
        if (IsValidTexture(*tex)) UnloadTexture(*tex);
        *tex = {};
    }
    surfaces.loaded = false;
}

const Texture2D* GetSurfaceTexture(const SurfaceSet2D& surfaces, SurfaceKind kind) {
    const Texture2D* tex = nullptr;
    switch (kind) {
        case SurfaceKind::PurpleIce: tex = &surfaces.purpleIce; break;
        case SurfaceKind::Stone:     tex = &surfaces.stone; break;
        case SurfaceKind::Lava:      tex = &surfaces.lava; break;
        case SurfaceKind::Quick:     tex = &surfaces.quick; break;
        case SurfaceKind::Grass:     tex = &surfaces.grass; break;
        case SurfaceKind::Ice:       tex = &surfaces.sice; break;
    }
    return (tex && IsValidTexture(*tex)) ? tex : nullptr;
}

void DrawSurfaceAt(const SurfaceSet2D& surfaces, SurfaceKind kind, Vector2 position, Color tint) {
    const Texture2D* tex = GetSurfaceTexture(surfaces, kind);
    if (!tex) return;
    DrawTexture(*tex, static_cast<int>(position.x), static_cast<int>(position.y), tint);
}

void DrawSurfaceRect(
    const SurfaceSet2D& surfaces,
    SurfaceKind kind,
    Rectangle source,
    Rectangle dest,
    Vector2 origin,
    float rotation,
    Color tint
) {
    const Texture2D* tex = GetSurfaceTexture(surfaces, kind);
    if (!tex) return;
    DrawTexturePro(*tex, source, dest, origin, rotation, tint);
}

bool DrawSurfaceForTileType(
    const SurfaceSet2D& surfaces,
    float tileType,
    Vector3 cubeCenter,
    Vector3 cubeSize,
    SurfaceKind chosenPicture,
    float extraOffset,
    Color tint
) {
    if (std::fabs(tileType - kTileType6) > kSurfaceEpsilon) {
        return false;
    }

    const Texture2D* tex = GetSurfaceTexture(surfaces, chosenPicture);
    if (!tex) return false;

    const float offset = (extraOffset > 0.0f) ? extraOffset : 1.0f;
    DrawTexturedTopQuad(*tex, cubeCenter, cubeSize, offset, tint);
    return true;
}

void DrawSurfaceFace(
    const SurfaceSet2D& surfaces,
    SurfaceKind kind,
    SurfaceSide side,
    Vector3 faceCenter,
    Vector3 cubeSize,
    Color tint
) {
    const Texture2D* tex = GetSurfaceTexture(surfaces, kind);
    if (!tex) return;

    // n = outward direction, r and u = the face's right and up (counter-clockwise from outside)
    Vector3 n{}, r{}, u{ 0.0f, 1.0f, 0.0f };
    switch (side) {
        case SurfaceSide::PosX: n = {  1, 0, 0 }; r = { 0, 0, -1 }; break;
        case SurfaceSide::NegX: n = { -1, 0, 0 }; r = { 0, 0,  1 }; break;
        case SurfaceSide::PosZ: n = { 0, 0,  1 }; r = {  1, 0, 0 }; break;
        case SurfaceSide::NegZ: n = { 0, 0, -1 }; r = { -1, 0, 0 }; break;
        case SurfaceSide::PosY: n = { 0,  1, 0 }; r = {  1, 0, 0 }; u = { 0, 0, -1 }; break;
        case SurfaceSide::NegY: n = { 0, -1, 0 }; r = {  1, 0, 0 }; u = { 0, 0,  1 }; break;
    }

    const auto corner = [&](float sr, float su) {
        rlTexCoord2f((sr + 1.0f) * 0.5f, (1.0f - su) * 0.5f);
        rlVertex3f(
            faceCenter.x + (r.x * sr + u.x * su) * cubeSize.x * 0.5f,
            faceCenter.y + (r.y * sr + u.y * su) * cubeSize.y * 0.5f,
            faceCenter.z + (r.z * sr + u.z * su) * cubeSize.z * 0.5f
        );
    };

    rlSetTexture(tex->id);
    rlBegin(RL_QUADS);
        rlColor4ub(tint.r, tint.g, tint.b, tint.a);
        rlNormal3f(n.x, n.y, n.z);
        corner(-1, -1);
        corner( 1, -1);
        corner( 1,  1);
        corner(-1,  1);
    rlEnd();
    rlSetTexture(0);
}