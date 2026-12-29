#include "renderer3d.hpp"
#include "world.hpp"
#include "player.hpp"
#include "vshader_shbin.h"
#include <cmath>
#include <cstring>

#define DISPLAY_TRANSFER_FLAGS \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
     GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
     GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

static inline uint32_t rgbaToC3DClear(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (uint32_t(r) << 24) | (uint32_t(g) << 16) | (uint32_t(b) << 8) | uint32_t(a);
}

// Visibility cull radius (metres): fog hides everything beyond this anyway.
static constexpr float VIEW_RADIUS = 46.0f;
static constexpr float VIEW_RADIUS2 = VIEW_RADIUS * VIEW_RADIUS;

static inline bool inView(const Player& player, float wx, float wz) {
    float dx = wx - player.x;
    float dz = wz - player.z;
    if (dx * dx + dz * dz > VIEW_RADIUS2) return false;
    // Behind-camera cull (forward = (-sin yaw, -cos yaw)). The third-person
    // camera sits ~5m behind the player, so keep a generous margin.
    float fx = -sinf(player.camYaw);
    float fz = -cosf(player.camYaw);
    return (dx * fx + dz * fz) > -10.0f;
}

bool Renderer3D::init() {
    m_targetLeft  = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    m_targetRight = C3D_RenderTargetCreate(240, 400, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    if (!m_targetLeft || !m_targetRight) return false;

    C3D_RenderTargetSetOutput(m_targetLeft,  GFX_TOP, GFX_LEFT,  DISPLAY_TRANSFER_FLAGS);
    C3D_RenderTargetSetOutput(m_targetRight, GFX_TOP, GFX_RIGHT, DISPLAY_TRANSFER_FLAGS);

    m_dvlb = DVLB_ParseFile((u32*)vshader_shbin, vshader_shbin_size);
    if (!m_dvlb) return false;
    shaderProgramInit(&m_program);
    shaderProgramSetVsh(&m_program, &m_dvlb->DVLE[0]);

    m_uLocProjection   = shaderInstanceGetUniformLocation(m_program.vertexShader, "projection");
    m_uLocModelView    = shaderInstanceGetUniformLocation(m_program.vertexShader, "modelView");
    m_uLocLightVec     = shaderInstanceGetUniformLocation(m_program.vertexShader, "lightVec");
    m_uLocLightColor   = shaderInstanceGetUniformLocation(m_program.vertexShader, "lightColor");
    m_uLocAmbientColor = shaderInstanceGetUniformLocation(m_program.vertexShader, "ambientColor");
    m_uLocTintColor    = shaderInstanceGetUniformLocation(m_program.vertexShader, "tintColor");
    m_uLocFogColor     = shaderInstanceGetUniformLocation(m_program.vertexShader, "fogColor");
    m_uLocFogParams    = shaderInstanceGetUniformLocation(m_program.vertexShader, "fogParams");

    AttrInfo_Init(&m_attrInfo);
    AttrInfo_AddLoader(&m_attrInfo, 0, GPU_FLOAT, 3); // v0: pos
    AttrInfo_AddLoader(&m_attrInfo, 1, GPU_FLOAT, 3); // v1: normal
    AttrInfo_AddLoader(&m_attrInfo, 2, GPU_FLOAT, 4); // v2: color

    if (!m_models.init()) return false;
    return true;
}

void Renderer3D::shutdown() {
    m_models.destroy();
    if (m_dvlb) {
        shaderProgramFree(&m_program);
        DVLB_Free(m_dvlb);
        m_dvlb = nullptr;
    }
    if (m_targetRight) { C3D_RenderTargetDelete(m_targetRight); m_targetRight = nullptr; }
    if (m_targetLeft)  { C3D_RenderTargetDelete(m_targetLeft);  m_targetLeft  = nullptr; }
}

void Renderer3D::restore3DState() {
    C3D_BindProgram(&m_program);
    C3D_SetAttrInfo(&m_attrInfo);

    C3D_TexBind(0, nullptr);
    C3D_TexEnv* env = C3D_GetTexEnv(0);
    C3D_TexEnvInit(env);
    C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, (GPU_TEVSRC)0, (GPU_TEVSRC)0);
    C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
    C3D_DirtyTexEnv(env);

    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_CullFace(GPU_CULL_BACK_CCW);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                   GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    for (int i = 1; i < 6; i++) {
        C3D_TexEnv* e = C3D_GetTexEnv(i);
        C3D_TexEnvInit(e);
        C3D_DirtyTexEnv(e);
    }
    m_boundVbo = nullptr;
}

void Renderer3D::bindMesh(const VboMesh& mesh) {
    if (m_boundVbo == mesh.vbo) return;
    BufInfo_Init(&m_bufInfo);
    BufInfo_Add(&m_bufInfo, mesh.vbo, sizeof(Vtx3D), 3, 0x210);
    C3D_SetBufInfo(&m_bufInfo);
    m_boundVbo = mesh.vbo;
}

void Renderer3D::drawMesh(const VboMesh& mesh, const C3D_Mtx& mv,
                          float tintR, float tintG, float tintB, float tintA,
                          bool unlit) {
    if (!mesh.valid()) return;
    bindMesh(mesh);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocModelView, &mv);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocTintColor,
                  tintR * m_fadeMult, tintG * m_fadeMult, tintB * m_fadeMult, tintA);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogParams,
                  20.0f, 1.0f / 55.0f, unlit ? 1.0f : 0.0f, 0.0f);
    C3D_DrawArrays(GPU_TRIANGLES, 0, mesh.vertexCount);
}

static inline C3D_Mtx makeBoxMV(const C3D_Mtx& view, float x, float y, float z,
                                float sx, float sy, float sz,
                                float rx = 0.0f, float ry = 0.0f, float rz = 0.0f) {
    C3D_Mtx mv;
    Mtx_Copy(&mv, &view);
    Mtx_Translate(&mv, x, y, z, true);
    if (ry != 0.0f) Mtx_RotateY(&mv, ry, true);
    if (rx != 0.0f) Mtx_RotateX(&mv, rx, true);
    if (rz != 0.0f) Mtx_RotateZ(&mv, rz, true);
    Mtx_Scale(&mv, sx, sy, sz);
    return mv;
}

static inline bool isWallChar(char ch) { return ch == '#'; }

static inline bool neighbourOpen(const World& world, int col, int row) {
    if (row == TUNNEL_ROW_I) {
        col %= MAZE_WIDTH;
        if (col < 0) col += MAZE_WIDTH;
    }
    char ch = world.cellAt(col, row);
    return ch != '#' && ch != '-';
}

// Convex corner of a wall block (open corridor on a horizontal AND a vertical
// side). These get a small raised pillar so entrances/corners read at a glance.
static bool wallIsCorner(const World& world, int col, int row) {
    bool horiz = neighbourOpen(world, col - 1, row) || neighbourOpen(world, col + 1, row);
    bool vert  = neighbourOpen(world, col, row - 1) || neighbourOpen(world, col, row + 1);
    return horiz && vert;
}

// A wall cell fully surrounded by walls can never be seen: skip it.
static bool wallExposed(const World& world, int col, int row) {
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

void Renderer3D::renderTopScreen(const World& world, const Player& player, float slider3D) {
    float fade = 1.0f;
    if (world.phase == PHASE_DYING) {
        fade = clampf(1.0f - world.phaseElapsed / 1.8f, 0.05f, 1.0f);
    }
    m_fadeMult = fade;
    float iod = slider3D * 0.12f;

    uint32_t clearCol = rgbaToC3DClear((uint8_t)(10 * fade),
                                       (uint8_t)(8 * fade),
                                       (uint8_t)(24 * fade), 255);

    updateCamera(player);

    C3D_RenderTargetClear(m_targetLeft, C3D_CLEAR_ALL, clearCol, 0);
    C3D_FrameDrawOn(m_targetLeft);
    renderEye(world, player, -iod, fade);
    C3D_FrameSplit(0);

    if (iod > 0.0f) {
        C3D_RenderTargetClear(m_targetRight, C3D_CLEAR_ALL, clearCol, 0);
        C3D_FrameDrawOn(m_targetRight);
        renderEye(world, player, iod, fade);
        C3D_FrameSplit(0);
    }
}

void Renderer3D::updateCamera(const Player& player) {
    // Close third-person chase camera: behind and above the player, looking
    // over her shoulder. The eye sits well above the low walls (1.15m) so the
    // camera never clips into geometry when cutting corners, and the player
    // can read corridors and approaching ghosts over the walls.
    float fx = -sinf(player.camYaw);
    float fz = -cosf(player.camYaw);
    const float backDist = 5.0f;
    const float eyeHeight = 3.4f;
    float desiredX = player.x - fx * backDist;
    float desiredY = eyeHeight + player.bobY * 0.5f;
    float desiredZ = player.z - fz * backDist;

    if (!m_camInit) {
        m_eyeX = desiredX; m_eyeY = desiredY; m_eyeZ = desiredZ;
        m_camInit = true;
        return;
    }
    float dx = desiredX - m_eyeX;
    float dy = desiredY - m_eyeY;
    float dz = desiredZ - m_eyeZ;
    float dist2 = dx * dx + dy * dy + dz * dz;
    if (dist2 > 625.0f) {
        // Teleport/respawn: snap instead of swooping across the maze
        m_eyeX = desiredX; m_eyeY = desiredY; m_eyeZ = desiredZ;
        return;
    }
    const float follow = 0.38f;
    m_eyeX += dx * follow;
    m_eyeY += dy * follow;
    m_eyeZ += dz * follow;
}

void Renderer3D::renderEye(const World& world, const Player& player, float eyeIod, float fadeMult) {
    restore3DState();

    C3D_Mtx proj;
    Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(player.fov), C3D_AspectRatioTop,
                        0.15f, 140.0f, eyeIod, 3.0f, false);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, m_uLocProjection, &proj);

    // Third-person view matrix (Pitfall-proven composition order:
    // pitch first, then yaw, then translate to the smoothed eye point)
    C3D_Mtx view;
    Mtx_Identity(&view);
    Mtx_RotateX(&view, m_camPitch, true);
    Mtx_RotateY(&view, -player.camYaw, true);
    Mtx_Translate(&view, -m_eyeX, -m_eyeY, -m_eyeZ, true);

    // Arcade neon lighting
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightVec,     0.30f, 0.85f, 0.45f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocLightColor,   0.55f, 0.50f, 0.65f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocAmbientColor, 0.62f, 0.58f, 0.70f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, m_uLocFogColor,     0.04f * fadeMult, 0.03f * fadeMult, 0.09f * fadeMult, 1.0f);

    renderMaze(world, player, view);
    renderPacMan(world, player, view);
    renderGhosts(world, player, view);
}

void Renderer3D::renderMaze(const World& world, const Player& player, const C3D_Mtx& view) {
    const float CELL = MAZE_CELL_SIZE;
    const float WH = MAZE_WALL_HEIGHT;

    // Floor: one big dark plane under the whole maze
    {
        C3D_Mtx mv = makeBoxMV(view, WORLD_W_F * 0.5f, 0.0f, WORLD_H_F * 0.5f,
                               WORLD_W_F + 8.0f, 1.0f, WORLD_H_F + 8.0f);
        drawMesh(m_models.unitPlane, mv, 0.10f, 0.09f, 0.22f, 1.0f);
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
                C3D_Mtx mv = makeBoxMV(view, cx, 0.0f, cz, CELL, WH, CELL);
                drawMesh(m_models.mazeWall, mv, 0.98f, 0.56f, 0.46f, 1.0f);
                // Light top cap (raised 2cm to avoid coplanar flicker)
                C3D_Mtx cap = makeBoxMV(view, cx, WH - 0.14f, cz, CELL * 1.01f, 0.32f, CELL * 1.01f);
                drawMesh(m_models.unitBox, cap, 1.0f, 0.74f, 0.64f, 1.0f);
                // Small raised pillar on convex corners: marks entrances/turns
                if (wallIsCorner(world, col, row)) {
                    C3D_Mtx pil = makeBoxMV(view, cx, WH + 0.37f, cz, 0.55f, 0.75f, 0.55f);
                    drawMesh(m_models.unitBox, pil, 1.0f, 0.82f, 0.72f, 1.0f);
                }
            } else if (ch == '-') {
                // Ghost-house door bar (lintel just above the low walls)
                if (!inView(player, cx, cz)) continue;
                C3D_Mtx mv = makeBoxMV(view, cx, 1.45f, cz, CELL * 0.92f, 0.20f, 0.18f);
                drawMesh(m_models.unitBox, mv, 1.0f, 0.55f, 0.75f, 1.0f, true);
            } else {
                PelletType pt = world.pelletAt(col, row);
                if (pt == PELLET_SMALL) {
                    if (!inView(player, cx, cz)) continue;
                    C3D_Mtx mv;
                    Mtx_Copy(&mv, &view);
                    Mtx_Translate(&mv, cx, 0.55f, cz, true);
                    drawMesh(m_models.pelletSmall, mv, 1.0f, 1.0f, 1.0f, 1.0f, true);
                } else if (pt == PELLET_POWER) {
                    if (!inView(player, cx, cz)) continue;
                    C3D_Mtx mv;
                    Mtx_Copy(&mv, &view);
                    Mtx_Translate(&mv, cx, 0.85f + 0.12f * sinf(world.time * 4.0f), cz, true);
                    Mtx_Scale(&mv, pulse, pulse, pulse);
                    drawMesh(m_models.pelletPower, mv, 1.0f, 0.88f, 0.30f, 1.0f, true);
                }
            }
        }
    }

    // Fruit (cherry voxel model bobbing along row 20)
    if (world.fruitActive && inView(player, world.fruitX, world.fruitZ)) {
        C3D_Mtx mv;
        Mtx_Copy(&mv, &view);
        Mtx_Translate(&mv, world.fruitX, 0.35f + 0.12f * sinf(world.time * 5.0f), world.fruitZ, true);
        Mtx_RotateY(&mv, world.time * 2.0f, true);
        drawMesh(m_models.fruit, mv, 1.0f, 1.0f, 1.0f, 1.0f);
    }
}

void Renderer3D::renderGhostEyes(const World& world, const GhostInstance& g, const C3D_Mtx& view) {
    (void)world;
    float yaw = yawForDir(g.faceDir);
    float fx = (float)dirDx(g.faceDir);
    float fz = (float)dirDz(g.faceDir);
    float rx = -fz, rz = fx; // right vector
    for (int s = -1; s <= 1; s += 2) {
        float ex = g.x + rx * (float)s * 0.30f + fx * 0.45f;
        float ez = g.z + rz * (float)s * 0.30f + fz * 0.45f;
        C3D_Mtx mv = makeBoxMV(view, ex, 1.35f, ez, 0.36f, 0.52f, 0.14f, 0.0f, yaw, 0.0f);
        drawMesh(m_models.unitBox, mv, 1.0f, 1.0f, 1.0f, 1.0f, true);
        float px = ex + fx * 0.10f;
        float pz = ez + fz * 0.10f;
        C3D_Mtx pm = makeBoxMV(view, px, 1.22f, pz, 0.20f, 0.24f, 0.10f, 0.0f, yaw, 0.0f);
        drawMesh(m_models.unitBox, pm, 0.15f, 0.25f, 1.0f, 1.0f, true);
    }
}

void Renderer3D::renderGhosts(const World& world, const Player& player, const C3D_Mtx& view) {
    const VboMesh* meshes[4] = {&m_models.ghostBlinky, &m_models.ghostPinky,
                                &m_models.ghostInky, &m_models.ghostClyde};
    bool frightened = player.frightenedTimer > 0.0f;
    bool flashWhite = frightened && player.frightenedTimer < 2.0f &&
                      sinf(world.time * 12.0f) > 0.0f;

    for (const auto& g : world.ghosts) {
        if (!g.active) continue;
        if (!inView(player, g.x, g.z)) continue;

        if (g.state == GHOST_EATEN || g.state == GHOST_ENTERING) {
            renderGhostEyes(world, g, view);
            continue;
        }

        C3D_Mtx mv;
        Mtx_Copy(&mv, &view);
        Mtx_Translate(&mv, g.x, 0.12f, g.z, true);
        Mtx_RotateY(&mv, yawForDir(g.faceDir), true);
        const VboMesh& mesh = *meshes[g.id & 3];

        if (g.state == GHOST_NORMAL && frightened && world.phase == PHASE_PLAYING) {
            if (flashWhite) drawMesh(mesh, mv, 1.0f, 0.95f, 0.95f, 1.0f, true);
            else drawMesh(mesh, mv, 0.28f, 0.32f, 1.0f, 1.0f, true);
        } else {
            drawMesh(mesh, mv, 1.0f, 1.0f, 1.0f, 1.0f);
        }
    }
}

void Renderer3D::renderPacMan(const World& world, const Player& player, const C3D_Mtx& view) {
    if (!m_models.pacMan.valid()) return;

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

    C3D_Mtx mv;
    Mtx_Copy(&mv, &view);
    Mtx_Translate(&mv, player.x, 0.08f + bobDip, player.z, true);
    Mtx_RotateY(&mv, yawForDir(player.facingDir) + extraYaw, true);
    Mtx_Scale(&mv, baseScale * chomp, baseScale, baseScale);
    drawMesh(m_models.pacMan, mv, 1.0f, 1.0f, 1.0f, 1.0f);
}
