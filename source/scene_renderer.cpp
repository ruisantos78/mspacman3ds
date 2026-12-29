#include "scene_renderer.hpp"
#include "gfx_backend.hpp"
#include "world.hpp"
#include "player.hpp"
#include <cmath>

namespace {

// Visibility cull radius (metres): fog hides everything beyond this anyway.
constexpr float VIEW_RADIUS = 46.0f;
constexpr float VIEW_RADIUS2 = VIEW_RADIUS * VIEW_RADIUS;

inline bool inView(const Player& player, float wx, float wz) {
    float dx = wx - player.x;
    float dz = wz - player.z;
    if (dx * dx + dz * dz > VIEW_RADIUS2) return false;
    // Behind-camera cull (forward = (-sin yaw, -cos yaw)). The third-person
    // camera sits ~5m behind the player, so keep a generous margin.
    float fx = -sinf(player.camYaw);
    float fz = -cosf(player.camYaw);
    return (dx * fx + dz * fz) > -10.0f;
}

inline bool isWallChar(char ch) { return ch == '#'; }

inline bool neighbourOpen(const World& world, int col, int row) {
    if (row == TUNNEL_ROW_I) {
        col %= MAZE_WIDTH;
        if (col < 0) col += MAZE_WIDTH;
    }
    char ch = world.cellAt(col, row);
    return ch != '#' && ch != '-';
}

// Convex corner of a wall block (open corridor on a horizontal AND a vertical
// side). These get a small raised pillar so entrances/corners read at a glance.
bool wallIsCorner(const World& world, int col, int row) {
    bool horiz = neighbourOpen(world, col - 1, row) || neighbourOpen(world, col + 1, row);
    bool vert  = neighbourOpen(world, col, row - 1) || neighbourOpen(world, col, row + 1);
    return horiz && vert;
}

// A wall cell fully surrounded by walls can never be seen: skip it.
bool wallExposed(const World& world, int col, int row) {
    static const int dc[4] = {1, -1, 0, 0};
    static const int dr[4] = {0, 0, 1, -1};
    for (int i = 0; i < 4; i++) {
        int nc = col + dc[i];
        int nr = row + dr[i];
        if (nr == TUNNEL_ROW_I) {
            nc %= MAZE_WIDTH;
            if (nc < 0) nc += MAZE_WIDTH;
        }
        if (!isWallChar(world.cellAt(nc, nr))) return true;
    }
    return false;
}

void renderMaze(GfxBackend& gfx, const World& world, const Player& player, const GfxMtx& view) {
    const ModelLibrary& models = gfx.models();
    const float CELL = MAZE_CELL_SIZE;
    const float WH = MAZE_WALL_HEIGHT;

    // Floor: one big dark plane under the whole maze
    {
        GfxMtx mv = gfxMakeBoxMV(view, WORLD_W_F * 0.5f, 0.0f, WORLD_H_F * 0.5f,
                                 WORLD_W_F + 8.0f, 1.0f, WORLD_H_F + 8.0f);
        gfx.drawMesh(models.unitPlane, mv, 0.10f, 0.09f, 0.22f, 1.0f);
    }

    float pulse = 1.0f + 0.22f * sinf(world.time * 6.0f);

    for (int row = 0; row < MAZE_HEIGHT; row++) {
        for (int col = 0; col < MAZE_WIDTH; col++) {
            char ch = world.cellAt(col, row);
            float cx = ((float)col + 0.5f) * CELL;
            float cz = ((float)row + 0.5f) * CELL;

            if (ch == '#') {
                if (!wallExposed(world, col, row)) continue;
                if (!inView(player, cx, cz)) continue;
                GfxMtx mv = gfxMakeBoxMV(view, cx, 0.0f, cz, CELL, WH, CELL);
                gfx.drawMesh(models.mazeWall, mv, 0.98f, 0.56f, 0.46f, 1.0f);
                // Light top cap (raised 2cm to avoid coplanar flicker)
                GfxMtx cap = gfxMakeBoxMV(view, cx, WH - 0.14f, cz, CELL * 1.01f, 0.32f, CELL * 1.01f);
                gfx.drawMesh(models.unitBox, cap, 1.0f, 0.74f, 0.64f, 1.0f);
                // Small raised pillar on convex corners: marks entrances/turns
                if (wallIsCorner(world, col, row)) {
                    GfxMtx pil = gfxMakeBoxMV(view, cx, WH + 0.37f, cz, 0.55f, 0.75f, 0.55f);
                    gfx.drawMesh(models.unitBox, pil, 1.0f, 0.82f, 0.72f, 1.0f);
                }
            } else if (ch == '-') {
                // Ghost-house door bar (lintel just above the low walls)
                if (!inView(player, cx, cz)) continue;
                GfxMtx mv = gfxMakeBoxMV(view, cx, 1.45f, cz, CELL * 0.92f, 0.20f, 0.18f);
                gfx.drawMesh(models.unitBox, mv, 1.0f, 0.55f, 0.75f, 1.0f, true);
            } else {
                PelletType pt = world.pelletAt(col, row);
                if (pt == PELLET_SMALL) {
                    if (!inView(player, cx, cz)) continue;
                    GfxMtx mv;
                    gfxMtxCopy(mv, view);
                    gfxMtxTranslate(mv, cx, 0.55f, cz);
                    gfx.drawMesh(models.pelletSmall, mv, 1.0f, 1.0f, 1.0f, 1.0f, true);
                } else if (pt == PELLET_POWER) {
                    if (!inView(player, cx, cz)) continue;
                    GfxMtx mv;
                    gfxMtxCopy(mv, view);
                    gfxMtxTranslate(mv, cx, 0.85f + 0.12f * sinf(world.time * 4.0f), cz);
                    gfxMtxScale(mv, pulse, pulse, pulse);
                    gfx.drawMesh(models.pelletPower, mv, 1.0f, 0.88f, 0.30f, 1.0f, true);
                }
            }
        }
    }

    // Fruit (cherry voxel model bobbing along row 23)
    if (world.fruitActive && inView(player, world.fruitX, world.fruitZ)) {
        GfxMtx mv;
        gfxMtxCopy(mv, view);
        gfxMtxTranslate(mv, world.fruitX, 0.35f + 0.12f * sinf(world.time * 5.0f), world.fruitZ);
        gfxMtxRotateY(mv, world.time * 2.0f);
        gfx.drawMesh(models.fruit, mv, 1.0f, 1.0f, 1.0f, 1.0f);
    }
}

void renderGhostEyes(GfxBackend& gfx, const GhostInstance& g, const GfxMtx& view) {
    const ModelLibrary& models = gfx.models();
    float yaw = yawForDir(g.faceDir);
    float fx = (float)dirDx(g.faceDir);
    float fz = (float)dirDz(g.faceDir);
    float rx = -fz, rz = fx; // right vector
    for (int s = -1; s <= 1; s += 2) {
        float ex = g.x + rx * (float)s * 0.30f + fx * 0.45f;
        float ez = g.z + rz * (float)s * 0.30f + fz * 0.45f;
        GfxMtx mv = gfxMakeBoxMV(view, ex, 1.35f, ez, 0.36f, 0.52f, 0.14f, 0.0f, yaw, 0.0f);
        gfx.drawMesh(models.unitBox, mv, 1.0f, 1.0f, 1.0f, 1.0f, true);
        float px = ex + fx * 0.10f;
        float pz = ez + fz * 0.10f;
        GfxMtx pm = gfxMakeBoxMV(view, px, 1.22f, pz, 0.20f, 0.24f, 0.10f, 0.0f, yaw, 0.0f);
        gfx.drawMesh(models.unitBox, pm, 0.15f, 0.25f, 1.0f, 1.0f, true);
    }
}

void renderGhosts(GfxBackend& gfx, const World& world, const Player& player, const GfxMtx& view) {
    const ModelLibrary& models = gfx.models();
    const VboMesh* meshes[4] = {&models.ghostBlinky, &models.ghostPinky,
                                &models.ghostInky, &models.ghostClyde};
    bool frightened = player.frightenedTimer > 0.0f;
    bool flashWhite = frightened && player.frightenedTimer < 2.0f &&
                      sinf(world.time * 12.0f) > 0.0f;

    for (const auto& g : world.ghosts) {
        if (!g.active) continue;
        if (!inView(player, g.x, g.z)) continue;

        if (g.state == GHOST_EATEN || g.state == GHOST_ENTERING) {
            renderGhostEyes(gfx, g, view);
            continue;
        }

        GfxMtx mv;
        gfxMtxCopy(mv, view);
        gfxMtxTranslate(mv, g.x, 0.12f, g.z);
        gfxMtxRotateY(mv, yawForDir(g.faceDir));
        const VboMesh& mesh = *meshes[g.id & 3];

        if (g.state == GHOST_NORMAL && frightened && world.phase == PHASE_PLAYING) {
            if (flashWhite) gfx.drawMesh(mesh, mv, 1.0f, 0.95f, 0.95f, 1.0f, true);
            else gfx.drawMesh(mesh, mv, 0.28f, 0.32f, 1.0f, 1.0f, true);
        } else {
            gfx.drawMesh(mesh, mv, 1.0f, 1.0f, 1.0f, 1.0f);
        }
    }
}

void renderPacMan(GfxBackend& gfx, const World& world, const Player& player, const GfxMtx& view) {
    const ModelLibrary& models = gfx.models();
    if (!models.pacMan.valid()) return;

    float extraYaw = 0.0f;
    float shrink = 1.0f;
    if (world.phase == PHASE_DYING) {
        // Death spin + shrink while the fade runs
        extraYaw = world.phaseElapsed * 9.0f;
        shrink = clampf(1.0f - world.phaseElapsed / 1.8f * 0.7f, 0.25f, 1.0f);
    }

    float chomp = player.moving ? 1.0f + 0.06f * sinf(player.animTime) : 1.0f;
    float bobDip = player.moving ? fabsf(sinf(player.bobPhase)) * 0.10f : 0.0f;
    float baseScale = 0.85f * shrink;

    GfxMtx mv;
    gfxMtxCopy(mv, view);
    gfxMtxTranslate(mv, player.x, 0.08f + bobDip, player.z);
    gfxMtxRotateY(mv, yawForDir(player.facingDir) + extraYaw);
    gfxMtxScale(mv, baseScale * chomp, baseScale, baseScale);
    gfx.drawMesh(models.pacMan, mv, 1.0f, 1.0f, 1.0f, 1.0f);
}

} // namespace

void ChaseCamera::update(const Player& player, bool bobEnabled) {
    // Close third-person chase camera: behind and above the player, looking
    // over her shoulder. The eye sits well above the low walls (1.15m) so the
    // camera never clips into geometry when cutting corners, and the player
    // can read corridors and approaching ghosts over the walls.
    float fx = -sinf(player.camYaw);
    float fz = -cosf(player.camYaw);
    const float backDist = 5.0f;
    const float eyeHeight = 3.4f;
    float desiredX = player.x - fx * backDist;
    float desiredY = eyeHeight + (bobEnabled ? player.bobY * 0.5f : 0.0f);
    float desiredZ = player.z - fz * backDist;

    if (!init) {
        eyeX = desiredX; eyeY = desiredY; eyeZ = desiredZ;
        init = true;
        return;
    }
    float dx = desiredX - eyeX;
    float dy = desiredY - eyeY;
    float dz = desiredZ - eyeZ;
    float dist2 = dx * dx + dy * dy + dz * dz;
    if (dist2 > 625.0f) {
        // Teleport/respawn: snap instead of swooping across the maze
        eyeX = desiredX; eyeY = desiredY; eyeZ = desiredZ;
        return;
    }
    const float follow = 0.38f;
    eyeX += dx * follow;
    eyeY += dy * follow;
    eyeZ += dz * follow;
}

namespace SceneRenderer {

void renderView(GfxBackend& gfx, const ChaseCamera& cam,
                const World& world, const Player& player,
                float eyeIod, float fadeMult, float aspect) {
    gfx.setFadeMult(fadeMult);
    gfx.setProjection(player.fov, aspect, 0.15f, 140.0f, eyeIod);

    // Third-person view matrix (Pitfall-proven composition order:
    // pitch first, then yaw, then translate to the smoothed eye point)
    GfxMtx view;
    gfxMtxIdentity(view);
    gfxMtxRotateX(view, cam.camPitch);
    gfxMtxRotateY(view, -player.camYaw);
    gfxMtxTranslate(view, -cam.eyeX, -cam.eyeY, -cam.eyeZ);

    // Arcade neon lighting
    gfx.setLighting(0.30f, 0.85f, 0.45f,
                    0.55f, 0.50f, 0.65f,
                    0.62f, 0.58f, 0.70f,
                    0.04f * fadeMult, 0.03f * fadeMult, 0.09f * fadeMult);

    renderMaze(gfx, world, player, view);
    renderPacMan(gfx, world, player, view);
    renderGhosts(gfx, world, player, view);
}

} // namespace SceneRenderer
