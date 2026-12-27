#include "enemysystem/emenysystem.h"
#include "levelsystem/level.h"
#include "player/player.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace {
    float ClampFloat(float v, float lo, float hi) {
        return std::max(lo, std::min(hi, v));
    }

    Vector3 NormalizeXZ(Vector3 v) {
        const float lenSq = v.x * v.x + v.z * v.z;
        if (lenSq <= 0.0001f) return { 0.0f, 0.0f, 0.0f };
        const float invLen = 1.0f / std::sqrt(lenSq);
        return { v.x * invLen, 0.0f, v.z * invLen };
    }

    void ResolveSphereBox(Vector3& pos, Vector3& vel, float radius, const MergedBox& box) {
        const Vector3 half{
            box.size.x * 0.5f,
            box.size.y * 0.5f,
            box.size.z * 0.5f
        };

        const float closestX = ClampFloat(pos.x, box.center.x - half.x, box.center.x + half.x);
        const float closestY = ClampFloat(pos.y, box.center.y - half.y, box.center.y + half.y);
        const float closestZ = ClampFloat(pos.z, box.center.z - half.z, box.center.z + half.z);

        const float dx = pos.x - closestX;
        const float dy = pos.y - closestY;
        const float dz = pos.z - closestZ;
        const float distSq = dx * dx + dy * dy + dz * dz;

        if (distSq >= radius * radius) return;

        const float dist = std::sqrt(distSq);
        if (dist > 0.0001f) {
            const float nx = dx / dist;
            const float ny = dy / dist;
            const float nz = dz / dist;
            const float overlap = radius - dist;

            pos.x += nx * overlap;
            pos.y += ny * overlap;
            pos.z += nz * overlap;

            const float vn = vel.x * nx + vel.y * ny + vel.z * nz;
            if (vn < 0.0f) {
                vel.x -= vn * nx;
                vel.y -= vn * ny;
                vel.z -= vn * nz;
            }
        } else {
            pos.y += radius;
            if (vel.y < 0.0f) vel.y = 0.0f;
        }
    }
}

void InitEnemies(std::vector<Enemy>& enemies) {
    enemies.clear();
}

void SpawnEnemy(std::vector<Enemy>& enemies, Vector3 pos, EnemyType type) {
    Enemy e{};
    e.pos = pos;
    e.pos.y -= 8.0f;
    e.type = type;
    e.alive = true;

    switch (type) {
        case EnemyType::Chaser:
            e.moveSpeed = 155.0f;
            e.color = { 150, 0, 75, 255 };
            break;
        case EnemyType::Jumper:
            e.moveSpeed = 0.0f;
            e.jumpSpeed = 1950.0f;
            e.color = { 70, 0, 0, 255 };
            e.radius = 42.0f;
            break;
    }

    enemies.push_back(e);
}

void SpawnEnemiesFromLevel(std::vector<Enemy>& enemies, const Level& level, EnemyType defaultType) {
    enemies.clear();
    for (const MergedBox& spawn : level.enemySpawns) {
        SpawnEnemy(enemies, spawn.center, defaultType);
    }
}

void UpdateEnemies(std::vector<Enemy>& enemies, const Player& player, const Level& level, float dt) {
    constexpr float gravity = 1800.0f;
    const bool playerJumped = IsKeyPressed(KEY_SPACE);

    for (Enemy& e : enemies) {
        if (!e.alive) continue;

        const Vector3 toPlayer{
            player.pos.x - e.pos.x,
            0.0f,
            player.pos.z - e.pos.z
        };
        const float dist = std::sqrt(toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z);
        const Vector3 dir = NormalizeXZ(toPlayer);

        e.vel.x = (dist > 1.0f and dist < 800.0f) ? dir.x * e.moveSpeed : 0.0f;
        e.vel.z = (dist > 1.0f and dist < 800.0f) ? dir.z * e.moveSpeed : 0.0f;

        if (e.type == EnemyType::Jumper) {
            const bool grounded = (e.pos.y <= 0.001f && std::fabs(e.vel.y) <= 0.001f);
            if (grounded) {
                std::random_device rd;
                std::mt19937 gen(rd());
                std::uniform_int_distribution<int> jumpRoll(1, 100);
                if (jumpRoll(gen) <= dt * 600) {
                    e.vel.y = e.jumpSpeed;
                }
            }

            e.vel.y -= gravity * dt * 1.6f;
            e.pos.y += e.vel.y * dt;

            if (e.pos.y < 0.0f) {
                e.pos.y = 0.0f;
                e.vel.y = 0.0f;
            }
        } else {
            e.vel.y = 0.0f;
        }

        e.pos.x += e.vel.x * dt;
        e.pos.z += e.vel.z * dt;

        if (e.type == EnemyType::Chaser) {
            for (const MergedBox& box : level.enemyOnlyColliders) {
                ResolveSphereBox(e.pos, e.vel, e.radius, box);
            }
        }
    }

    // Separate Chaser vs. Chaser pairs so they collide and don't pile up
    for (size_t i = 0; i < enemies.size(); ++i) {
        Enemy& a = enemies[i];
        if (!a.alive || a.type != EnemyType::Chaser) continue;

        for (size_t j = i + 1; j < enemies.size(); ++j) {
            Enemy& b = enemies[j];
            if (!b.alive || b.type != EnemyType::Chaser) continue;

            const float dx = b.pos.x - a.pos.x;
            const float dy = b.pos.y - a.pos.y;
            const float dz = b.pos.z - a.pos.z;
            const float distSq = dx * dx + dy * dy + dz * dz;
            const float minDist = a.radius + b.radius;

            if (distSq >= minDist * minDist) continue;

            float nx = 0.0f, ny = 0.0f, nz = 0.0f;
            float overlap = 0.0f;

            if (distSq > 0.0001f) {
                const float dist = std::sqrt(distSq);
                nx = dx / dist;
                ny = dy / dist;
                nz = dz / dist;
                overlap = minDist - dist;
            } else {
                nx = 1.0f;
                overlap = minDist;
            }

            const float halfOverlap = overlap * 0.5f;
            a.pos.x -= nx * halfOverlap;
            a.pos.y -= ny * halfOverlap;
            a.pos.z -= nz * halfOverlap;

            b.pos.x += nx * halfOverlap;
            b.pos.y += ny * halfOverlap;
            b.pos.z += nz * halfOverlap;

            const float rvx = b.vel.x - a.vel.x;
            const float rvy = b.vel.y - a.vel.y;
            const float rvz = b.vel.z - a.vel.z;
            const float velAlongNormal = rvx * nx + rvy * ny + rvz * nz;

            if (velAlongNormal < 0.0f) {
                const float impulse = -velAlongNormal * 0.5f;
                a.vel.x -= nx * impulse;
                a.vel.y -= ny * impulse;
                a.vel.z -= nz * impulse;

                b.vel.x += nx * impulse;
                b.vel.y += ny * impulse;
                b.vel.z += nz * impulse;
            }
        }
    }

    // Delete (deactivate) any Chaser + Jumper pair that collides
    for (size_t i = 0; i < enemies.size(); ++i) {
        Enemy& a = enemies[i];
        if (!a.alive) continue;

        for (size_t j = i + 1; j < enemies.size(); ++j) {
            Enemy& b = enemies[j];
            if (!b.alive) continue;

            const bool isPair =
                (a.type == EnemyType::Chaser && b.type == EnemyType::Jumper) ||
                (a.type == EnemyType::Jumper && b.type == EnemyType::Chaser);
            if (!isPair) continue;

            const float dx = a.pos.x - b.pos.x;
            const float dy = a.pos.y - b.pos.y;
            const float dz = a.pos.z - b.pos.z;
            const float distSq = dx * dx + dy * dy + dz * dz;
            const float radiusSum = a.radius + b.radius;

            if (distSq <= radiusSum * radiusSum) {
                a.alive = false;
                b.alive = false;
                break;
            }
        }
    }
}

void ReloadEnemies(std::vector<Enemy>& enemies, const Level& level, EnemyType defaultType) {
    enemies.clear();
    SpawnEnemiesFromLevel(enemies, level, defaultType);

    // Optional: only keep if EnemyType::Jumper and level.jumperSpawns exist in your current headers
    for (const MergedBox& spawn : level.jumperSpawns) {
        SpawnEnemy(enemies, spawn.center, EnemyType::Jumper);
    }
}

void DrawEnemies(const std::vector<Enemy>& enemies) {
    for (const Enemy& e : enemies) {
        if (!e.alive) continue;
        DrawSphere(e.pos, e.radius, e.color);
        DrawSphereWires(e.pos, e.radius, 8, 8, BLACK);
    }
}