#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include <cstdio>
#include <vector>

#include "camera/camera.h"
#include "levelsystem/level.h"
#include "player/player.h"
#include "physicsystem/physicsystem.h"
#include "shadowsystem/shadowsystem.h"
#include "Collisionsystem/colliionsysem.h"
#include "enemysystem/emenysystem.h"
#include "2d_surface/2d_surface.h"// or enemysystem/eemysystem.h if not renamed

#define MAX_LIGHTS 4

enum LightType {
    LIGHT_DIRECTIONAL = 0,
    LIGHT_POINT
};

struct Light {
    int type;
    bool enabled;
    Vector3 position;
    Vector3 target;
    Color color;
    float attenuation;

    int enabledLoc;
    int typeLoc;
    int positionLoc;
    int targetLoc;
    int colorLoc;
    int attenuationLoc;
};

struct ShadowMap {
    unsigned int fboId;
    unsigned int depthTexId;
    int width;
    int height;
};

inline ShadowMap CreateShadowMap(int width, int height) {
    ShadowMap map{};
    map.width = width;
    map.height = height;

    map.fboId = rlLoadFramebuffer();
    map.depthTexId = rlLoadTextureDepth(width, height, false);

    if (map.fboId != 0 && map.depthTexId != 0) {
        rlFramebufferAttach(map.fboId, map.depthTexId, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
        if (!rlFramebufferComplete(map.fboId)) {
            std::printf("[SHADOW] Framebuffer incomplete (%dx%d)\n", width, height);
        }
    }

    return map;
}

inline void DestroyShadowMap(ShadowMap& map) {
    if (map.depthTexId != 0) rlUnloadTexture(map.depthTexId);
    if (map.fboId != 0) rlUnloadFramebuffer(map.fboId);
    map = {};
}


inline Light CreateLight(int type, Vector3 position, Vector3 target, Color color, Shader shader) {
    static int lightsCount = 0;
    Light light = {};

    if (lightsCount < MAX_LIGHTS) {
        light.enabled = true;
        light.type = type;
        light.position = position;
        light.target = target;
        light.color = color;
        light.attenuation = 0.5f;

        char name[32];
        snprintf(name, sizeof(name), "lights[%d].enabled", lightsCount);
        light.enabledLoc = GetShaderLocation(shader, name);

        snprintf(name, sizeof(name), "lights[%d].type", lightsCount);
        light.typeLoc = GetShaderLocation(shader, name);

        snprintf(name, sizeof(name), "lights[%d].position", lightsCount);
        light.positionLoc = GetShaderLocation(shader, name);

        snprintf(name, sizeof(name), "lights[%d].target", lightsCount);
        light.targetLoc = GetShaderLocation(shader, name);

        snprintf(name, sizeof(name), "lights[%d].color", lightsCount);
        light.colorLoc = GetShaderLocation(shader, name);

        snprintf(name, sizeof(name), "lights[%d].attenuation", lightsCount);
        light.attenuationLoc = GetShaderLocation(shader, name);

        lightsCount++;
    }

    return light;
}

inline void UpdateLightValues(Shader shader, Light light) {
    int enabled = light.enabled ? 1 : 0;
    if (light.enabledLoc >= 0) SetShaderValue(shader, light.enabledLoc, &enabled, SHADER_UNIFORM_INT);
    if (light.typeLoc >= 0) SetShaderValue(shader, light.typeLoc, &light.type, SHADER_UNIFORM_INT);

    float position[3] = { light.position.x, light.position.y, light.position.z };
    if (light.positionLoc >= 0) SetShaderValue(shader, light.positionLoc, position, SHADER_UNIFORM_VEC3);

    float target[3] = { light.target.x, light.target.y, light.target.z };
    if (light.targetLoc >= 0) SetShaderValue(shader, light.targetLoc, target, SHADER_UNIFORM_VEC3);

    float color[4] = {
        static_cast<float>(light.color.r) / 255.0f,
        static_cast<float>(light.color.g) / 255.0f,
        static_cast<float>(light.color.b) / 255.0f,
        static_cast<float>(light.color.a) / 255.0f
    };
    if (light.colorLoc >= 0) SetShaderValue(shader, light.colorLoc, color, SHADER_UNIFORM_VEC4);
    if (light.attenuationLoc >= 0) SetShaderValue(shader, light.attenuationLoc, &light.attenuation, SHADER_UNIFORM_FLOAT);
}

inline void SetModelShader(Model& model, Shader shader) {
    for (int i = 0; i < model.materialCount; i++) {
        model.materials[i].shader = shader;
    }
}


namespace {
    void ReloadAllEnemies(std::vector<Enemy>& enemies, const Level& level) {
        InitEnemies(enemies);
        SpawnEnemiesFromLevel(enemies, level, EnemyType::Chaser);

        for (const MergedBox& spawn : level.jumperSpawns) {
            SpawnEnemy(enemies, spawn.center, EnemyType::Jumper);
        }
    }
}


int main() {
    int monitor = GetCurrentMonitor();
    int screenWidth = GetMonitorWidth(monitor);
    int screenHeight = GetMonitorHeight(monitor);
    InitWindow(screenWidth, screenHeight, "Raylib 3D - Voxel Shadow Mapping");
    SetTargetFPS(3900);

    SurfaceSet2D surfaces{};
    InitSurfaceSet2D(surfaces, "pictures");

    Model cubeModel = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    Shader defaultShader = cubeModel.materials[0].shader;
    Texture2D defaultAlbedo = cubeModel.materials[0].maps[MATERIAL_MAP_ALBEDO].texture;

    Shader shadowShader = LoadShader("shaders/glsl330/shadow.vs", "shaders/glsl330/shadow.fs");
    Shader lightingShader = LoadShader("shaders/glsl330/lighting_shadow.vs", "shaders/glsl330/lighting_shadow.fs");

    bool hasShadowShaders = IsShaderValid(shadowShader) && IsShaderValid(lightingShader);

    int lightVPLoc = -1;
    int shadowMapLoc = -1;
    int noiseScaleLoc = -1;
    int noiseGreenDeltaLoc = -1;
    int noiseEnabledLoc = -1;
    int shadowMapSlot = 10;

    float noiseScale = 0.02f;
    float noiseGreenDelta = 10.0f / 255.0f;
    int noiseEnabled = 1;

    if (hasShadowShaders) {
        lightingShader.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(lightingShader, "viewPos");

        int ambientLoc = GetShaderLocation(lightingShader, "ambient");
        float ambient[4] = { 1.5f, 1.5f, 1.5f, 1.0f };
        if (ambientLoc >= 0) {
            SetShaderValue(lightingShader, ambientLoc, ambient, SHADER_UNIFORM_VEC4);
        }

        lightVPLoc = GetShaderLocation(lightingShader, "lightVP");
        shadowMapLoc = GetShaderLocation(lightingShader, "shadowMap");
        noiseScaleLoc = GetShaderLocation(lightingShader, "noiseScale");
        noiseGreenDeltaLoc = GetShaderLocation(lightingShader, "noiseGreenDelta");
        noiseEnabledLoc = GetShaderLocation(lightingShader, "noiseEnabled");

        if (noiseScaleLoc >= 0) SetShaderValue(lightingShader, noiseScaleLoc, &noiseScale, SHADER_UNIFORM_FLOAT);
        if (noiseGreenDeltaLoc >= 0) SetShaderValue(lightingShader, noiseGreenDeltaLoc, &noiseGreenDelta, SHADER_UNIFORM_FLOAT);
        if (noiseEnabledLoc >= 0) SetShaderValue(lightingShader, noiseEnabledLoc, &noiseEnabled, SHADER_UNIFORM_INT);
    }

    ShadowMap shadowMap = CreateShadowMap(2048, 2048);
    bool hasShadowMap = (shadowMap.fboId != 0 && shadowMap.depthTexId != 0 && rlFramebufferComplete(shadowMap.fboId));

    Vector3 sunOffset = { 1800.0f, 2600.0f, 1800.0f };
    Light sunLight = CreateLight(
        LIGHT_DIRECTIONAL,
        sunOffset,
        Vector3{ 0.0f, 0.0f, 0.0f },
        WHITE,
        hasShadowShaders ? lightingShader : defaultShader
    );

    Vector3 cameraOffset = { 3100.0f, 4500.0f, 3010.0f };
    float rotateSpeed = 0.03f;
    GameCamera gameCamera = InitGameCamera(Vector3{ 350.0f, 0.0f, 0.0f }, cameraOffset, rotateSpeed);

    static Level level{};
    InitLevel(level);

    std::vector<Enemy> enemies;
    ReloadAllEnemies(enemies, level);

    Player player;
    InitPlayer(player, gameCamera);

    bool showShadowDebug = false;
    bool useFallbackCubes = !hasShadowShaders;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.05f) dt = 0.05f;

        if (IsKeyPressed(KEY_F5)) {
            LoadVoxIntoLevel("level1.vox", level);
            ReloadAllEnemies(enemies, level);
        }
        if (IsKeyPressed(KEY_F6)) {
            showShadowDebug = !showShadowDebug;
        }
        if (IsKeyPressed(KEY_F7)) {
            noiseEnabled = (noiseEnabled == 1) ? 0 : 1;
            if (hasShadowShaders && noiseEnabledLoc >= 0) {
                SetShaderValue(lightingShader, noiseEnabledLoc, &noiseEnabled, SHADER_UNIFORM_INT);
            }
        }
        if (IsKeyPressed(KEY_F8)) {
            useFallbackCubes = !useFallbackCubes;
        }

        UpdatePlayer(player, gameCamera, dt);
        ResolvePlayerLevelCollisions(player, level, enemies, dt);
        UpdateEnemies(enemies, player, level, dt);
        EnemyCollision(player, level, enemies);
        UpdateGameCamera(gameCamera, player, dt);
        ResolveCameraLevelCollisions(gameCamera, level, dt);

        sunLight.target = player.pos;
        sunLight.position = Vector3Add(player.pos, sunOffset);

        const float orthoHalfSize = 3500.0f;
        Matrix lightView = MatrixLookAt(sunLight.position, sunLight.target, Vector3{ 0.0f, 1.0f, 0.0f });
        Matrix lightProj = MatrixOrtho(-orthoHalfSize, orthoHalfSize, -orthoHalfSize, orthoHalfSize, 100.0f, 12000.0f);
        Matrix lightVP = MatrixMultiply(lightProj, lightView);

        ShadowData shadow = ComputePlayerShadow(player, level);

        // --- PASS 1: Shadow map ---
        if (hasShadowShaders && hasShadowMap) {
            Camera3D lightCam{};
            lightCam.position = sunLight.position;
            lightCam.target = sunLight.target;
            lightCam.up = { 0.0f, 1.0f, 0.0f };
            lightCam.fovy = orthoHalfSize * 2.0f;
            lightCam.projection = CAMERA_ORTHOGRAPHIC;

            rlEnableFramebuffer(shadowMap.fboId);
            rlViewport(0, 0, shadowMap.width, shadowMap.height);
            rlClearScreenBuffers();
            rlDisableBackfaceCulling();

            SetModelShader(cubeModel, shadowShader);
            BeginMode3D(lightCam);
                rlSetMatrixProjection(lightProj);
                rlSetMatrixModelview(lightView);
                DrawLevel(level, cubeModel);
                DrawEnemies(enemies);
                rlDrawRenderBatchActive();
            EndMode3D();

            rlEnableBackfaceCulling();
            rlDisableFramebuffer();
            rlViewport(0, 0, GetScreenWidth(), GetScreenHeight());
        }

        // --- PASS 2: Main camera ---
        if (hasShadowShaders) {
            float cameraPos[3] = { gameCamera.camera.position.x, gameCamera.camera.position.y, gameCamera.camera.position.z };
            if (lightingShader.locs[SHADER_LOC_VECTOR_VIEW] >= 0) {
                SetShaderValue(lightingShader, lightingShader.locs[SHADER_LOC_VECTOR_VIEW], cameraPos, SHADER_UNIFORM_VEC3);
            }
            if (lightVPLoc >= 0) {
                SetShaderValueMatrix(lightingShader, lightVPLoc, lightVP);
            }
            if (noiseScaleLoc >= 0) {
                SetShaderValue(lightingShader, noiseScaleLoc, &noiseScale, SHADER_UNIFORM_FLOAT);
            }
            if (noiseGreenDeltaLoc >= 0) {
                SetShaderValue(lightingShader, noiseGreenDeltaLoc, &noiseGreenDelta, SHADER_UNIFORM_FLOAT);
            }
            if (noiseEnabledLoc >= 0) {
                SetShaderValue(lightingShader, noiseEnabledLoc, &noiseEnabled, SHADER_UNIFORM_INT);
            }
            UpdateLightValues(lightingShader, sunLight);
        }

                BeginDrawing();
            ClearBackground(BLACK);

            BeginMode3D(gameCamera.camera);
            rlSetClipPlanes(0.2f, 20000.0f);
                DrawPlayer(player);

                // Ensure cubeModel keeps a valid shader & albedo texture before drawing
                cubeModel.materials[0].maps[MATERIAL_MAP_ALBEDO].texture = defaultAlbedo;

                // Single-color / solid voxel pass (uses defaultShader so 1-color voxels always render)
                SetModelShader(cubeModel, defaultShader);
                DrawVoxelCubes(level);
                rlDrawRenderBatchActive();

                if (!useFallbackCubes && hasShadowShaders && hasShadowMap) {
                    SetModelShader(cubeModel, lightingShader);
                    rlActiveTextureSlot(shadowMapSlot);
                    rlEnableTexture(shadowMap.depthTexId);
                    if (shadowMapLoc >= 0) {
                        SetShaderValue(lightingShader, shadowMapLoc, &shadowMapSlot, SHADER_UNIFORM_INT);
                    }

                    DrawLevel(level, cubeModel);
                    rlDrawRenderBatchActive();

                    rlActiveTextureSlot(shadowMapSlot);
                    rlDisableTexture();
                    rlActiveTextureSlot(0);
                } else {
                    DrawFallbackLevelCubes(level, cubeModel, defaultShader);
                    rlDrawRenderBatchActive();
                }

                SetModelShader(cubeModel, defaultShader);
                DrawEnemies(enemies);
                rlDrawRenderBatchActive();

                // 2D surface overlays (offset slightly / depth-masked so 1-color voxels stay visible)
                if (surfaces.loaded &&
                    level.tilemap_type.size() == gridVoxelCount &&
                    level.cubePositions.size() == gridVoxelCount &&
                    level.cubeSizes.size() == gridVoxelCount) {
                    BeginBlendMode(BLEND_ALPHA);
                    rlDisableDepthMask();
                    for (int x = 0; x < gridSizeX; ++x) {
                        for (int y = 0; y < gridSizeY; ++y) {
                            for (int z = 0; z < gridSizeZ; ++z) {
                                const std::size_t idx = VoxelIndex(x, y, z);
                                const float tileType = level.tilemap_type[idx];
                                if (tileType > 0.0f) {
                                    DrawSurfaceForTileType(
                                        surfaces,
                                        tileType,
                                        level.cubePositions[idx],
                                        level.cubeSizes[idx],
                                        SurfaceKind::Stone,
                                        1.0f
                                    );
                                }
                            }
                        }
                    }
                    rlDrawRenderBatchActive();
                    rlEnableDepthMask();
                    EndBlendMode();
                }

                BeginBlendMode(BLEND_ALPHA);
                    rlDisableDepthMask();
                    DrawPlayerShadow(shadow);
                    rlEnableDepthMask();
                EndBlendMode();

                DrawGrid(20, 100.0f);
            EndMode3D();

            if (showShadowDebug && hasShadowMap) {
                Texture2D depthPreview{};
                depthPreview.id = shadowMap.depthTexId;
                depthPreview.width = shadowMap.width;
                depthPreview.height = shadowMap.height;
                depthPreview.mipmaps = 1;
                depthPreview.format = PIXELFORMAT_UNCOMPRESSED_GRAYSCALE;

                const float previewSize = 220.0f;
                Rectangle src = { 0.0f, (float)shadowMap.height, (float)shadowMap.width, -(float)shadowMap.height };
                Rectangle dst = { (float)GetScreenWidth() - previewSize - 12.0f, 12.0f, previewSize, previewSize };
                DrawRectangleLinesEx(dst, 2.0f, RAYWHITE);
                DrawTexturePro(depthPreview, src, dst, Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
            }

            DrawFPS(10, 36);
            DrawText(TextFormat("Coins: %.0f", player.coins), 10, 62, 20, GOLD);
            DrawText(TextFormat("Enemies: %d", (int)enemies.size()), 10, 88, 20, RAYWHITE);
            DrawText(TextFormat("Shaders:%d FBO:%d Fallback:%d [F8]", hasShadowShaders, hasShadowMap, useFallbackCubes), 10, 114, 18, RAYWHITE);
        EndDrawing();
    }

    SetModelShader(cubeModel, defaultShader);
    DestroyShadowMap(shadowMap);
    if (IsShaderValid(shadowShader)) UnloadShader(shadowShader);
    if (IsShaderValid(lightingShader)) UnloadShader(lightingShader);
    UnloadModel(cubeModel);
    CloseWindow();
    return 0;
}
