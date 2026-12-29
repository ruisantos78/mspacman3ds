#include <emscripten/emscripten.h>
#include <cstdio>
#include <cstdarg>
#include <cmath>
#include "types.hpp"
#include "world.hpp"
#include "player.hpp"
#include "audio.hpp"
#include "models.hpp"
#include "gfx_backend.hpp"
#include "scene_renderer.hpp"

// Global audio system referenced by player.cpp
AudioSystem g_audio;

namespace {

static ModelLibrary g_models;
static GfxBackend   g_gfx;
static ChaseCamera  g_cam;
static World        g_world;
static Player       g_player;
static Settings     g_settings;
static GameState    g_state = STATE_MENU;
static bool         g_headBob = true;

static int  g_viewW = 1280;
static int  g_viewH = 720;
static bool g_ready = false;

static InputState g_input;
static char g_hudJson[4096];

static void jsonAppend(size_t& pos, const char* fmt, ...) {
    if (pos >= sizeof(g_hudJson) - 1) return;
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(g_hudJson + pos, sizeof(g_hudJson) - pos, fmt, args);
    va_end(args);
    if (n > 0) {
        pos += (size_t)n;
        if (pos >= sizeof(g_hudJson)) pos = sizeof(g_hudJson) - 1;
    }
}

static void buildHudJson(float fade) {
    char grid[MAZE_WIDTH * MAZE_HEIGHT + 1];
    int gi = 0;
    for (int r = 0; r < MAZE_HEIGHT; r++) {
        for (int c = 0; c < MAZE_WIDTH; c++) {
            char ch = g_world.cellAt(c, r);
            if (ch == '#' || ch == '-') {
                grid[gi++] = ch;
            } else {
                PelletType pt = g_world.pelletAt(c, r);
                if (pt == PELLET_SMALL) grid[gi++] = '.';
                else if (pt == PELLET_POWER) grid[gi++] = 'o';
                else grid[gi++] = ' ';
            }
        }
    }
    grid[gi] = '\0';

    uint32_t rec = g_settings.highScore > (uint32_t)g_player.score
        ? g_settings.highScore
        : (g_player.score > 0 ? (uint32_t)g_player.score : 0u);

    size_t p = 0;
    g_hudJson[0] = '\0';
    jsonAppend(p,
        "{\"state\":%d,\"phase\":%d,\"time\":%.2f,\"score\":%d,\"highScore\":%u,"
        "\"newRecord\":%d,\"lives\":%d,\"level\":%d,\"rack\":%d,\"dots\":%d,"
        "\"frightTimer\":%.3f,\"frightDur\":%.3f,"
        "\"fruitActive\":%d,\"fruitX\":%.2f,\"fruitZ\":%.2f,\"fruitPts\":%d,"
        "\"fruitScoreTimer\":%.2f,\"lastFruitPts\":%d,"
        "\"lastEatPts\":%d,\"lastEatTimer\":%.2f,"
        "\"fade\":%.3f,\"px\":%.2f,\"pz\":%.2f,\"camYaw\":%.4f,"
        "\"mazeW\":%d,\"mazeH\":%d,\"cell\":%.2f,\"ghosts\":[",
        (int)g_state,
        (int)g_world.phase,
        g_world.time,
        (int)(g_player.score > 0 ? g_player.score : 0),
        (unsigned)rec,
        g_player.newRecord ? 1 : 0,
        (int)g_player.lives,
        g_world.level,
        g_world.rack,
        g_world.pelletsRemaining,
        g_player.frightenedTimer,
        g_world.frightenedDuration,
        g_world.fruitActive ? 1 : 0,
        g_world.fruitX,
        g_world.fruitZ,
        g_world.fruitPoints,
        g_world.fruitScoreTimer,
        g_world.lastFruitPoints,
        g_player.lastEatPoints,
        g_player.lastEatTimer,
        fade,
        g_player.x,
        g_player.z,
        g_player.camYaw,
        MAZE_WIDTH,
        MAZE_HEIGHT,
        MAZE_CELL_SIZE);

    bool first = true;
    for (const auto& g : g_world.ghosts) {
        if (!g.active) continue;
        jsonAppend(p, "%s{\"id\":%d,\"x\":%.2f,\"z\":%.2f,\"st\":%d}",
                   first ? "" : ",", g.id, g.x, g.z, (int)g.state);
        first = false;
    }

    jsonAppend(p, "],\"grid\":\"%s\"}", grid);
}

static void startFreshRun() {
    g_player.reset();
    g_world.fullReset();
    g_world.resetPositions(g_player);
    g_cam.reset();
    g_audio.setFrightenedMusic(false, 1.0f);
}

} // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE
int web_init(int width, int height) {
    g_viewW = width > 0 ? width : 1280;
    g_viewH = height > 0 ? height : 720;

    g_settings.lang = LANG_EN;
    g_settings.soundEnabled = true;
    g_settings.minimapEnabled = true;

    g_audio.init();
    g_audio.setEnabled(g_settings.soundEnabled);

    if (!g_models.init()) {
        printf("[Web] ModelLibrary::init failed\n");
        return 0;
    }
    if (!g_gfx.init(g_models)) {
        printf("[Web] GfxBackend::init failed\n");
        return 0;
    }
    g_world.init();
    g_player.reset();
    g_world.resetPositions(g_player);
    g_cam.reset();
    g_state = STATE_MENU;
    g_ready = true;
    buildHudJson(1.0f);
    return 1;
}

EMSCRIPTEN_KEEPALIVE
void web_resize(int width, int height) {
    g_viewW = width > 0 ? width : 1;
    g_viewH = height > 0 ? height : 1;
}

EMSCRIPTEN_KEEPALIVE
void web_set_input(int up, int down, int left, int right, float axisX, float axisY) {
    g_input.wantUp    = (up != 0);
    g_input.wantDown  = (down != 0);
    g_input.wantLeft  = (left != 0);
    g_input.wantRight = (right != 0);
    g_input.circleX   = clampf(axisX, -1.0f, 1.0f);
    g_input.circleY   = clampf(axisY, -1.0f, 1.0f);
}

EMSCRIPTEN_KEEPALIVE
void web_start_run() {
    startFreshRun();
    g_audio.playStart();
    g_state = STATE_PLAYING;
}

EMSCRIPTEN_KEEPALIVE
void web_set_paused(int paused) {
    if (g_state == STATE_PLAYING && paused) {
        g_audio.setFrightenedMusic(false, 1.0f);
        g_state = STATE_PAUSED;
    } else if (g_state == STATE_PAUSED && !paused) {
        g_audio.playSelect();
        g_state = STATE_PLAYING;
    }
}

EMSCRIPTEN_KEEPALIVE
void web_return_menu() {
    startFreshRun();
    g_state = STATE_MENU;
}

EMSCRIPTEN_KEEPALIVE
void web_set_sound(int enabled) {
    g_settings.soundEnabled = (enabled != 0);
    g_audio.setEnabled(g_settings.soundEnabled);
}

EMSCRIPTEN_KEEPALIVE
void web_set_lang(int lang) {
    g_settings.lang = (lang == 0) ? LANG_PT : LANG_EN;
}

EMSCRIPTEN_KEEPALIVE
void web_set_minimap(int enabled) {
    g_settings.minimapEnabled = (enabled != 0);
}

EMSCRIPTEN_KEEPALIVE
void web_set_headbob(int enabled) {
    g_headBob = (enabled != 0);
}

EMSCRIPTEN_KEEPALIVE
void web_set_high_score(uint32_t hs) {
    if (hs > g_settings.highScore) g_settings.highScore = hs;
}

EMSCRIPTEN_KEEPALIVE
void web_play_click() {
    g_audio.playClick();
}

EMSCRIPTEN_KEEPALIVE
void web_step_and_render(float delta) {
    if (!g_ready) return;
    if (delta < 0.0f) delta = 0.0f;
    if (delta > 0.08f) delta = 0.08f;

    if (g_state == STATE_PLAYING) {
        g_player.update(delta, g_input, g_world, g_settings);
        g_world.update(delta, g_player);

        if (g_player.isGameOver) {
            g_audio.setFrightenedMusic(false, 1.0f);
            g_player.newRecord = (g_player.score > 0 && (uint32_t)g_player.score > g_settings.highScore);
            if (g_player.newRecord) g_settings.highScore = (uint32_t)g_player.score;
            g_state = STATE_GAMEOVER;
        }
    } else if (g_state == STATE_MENU) {
        // Living attract-mode backdrop: slow pan from the spawn point
        g_player.yaw += delta * 0.18f;
        g_player.camYaw = g_player.yaw;
        g_world.update(delta * 0.7f, g_player);
    }

    float fade = 1.0f;
    if (g_world.phase == PHASE_DYING) {
        fade = clampf(1.0f - g_world.phaseElapsed / 1.8f, 0.05f, 1.0f);
    }
    float aspect = (g_viewH > 0) ? ((float)g_viewW / (float)g_viewH) : (16.0f / 9.0f);

    g_cam.update(g_player, g_headBob);
    g_gfx.beginFrame(g_viewW, g_viewH,
                     (10.0f / 255.0f) * fade,
                     (8.0f / 255.0f) * fade,
                     (24.0f / 255.0f) * fade);
    SceneRenderer::renderView(g_gfx, g_cam, g_world, g_player, 0.0f, fade, aspect);

    buildHudJson(fade);
}

EMSCRIPTEN_KEEPALIVE
const char* web_get_hud_json() {
    return g_hudJson;
}

} // extern "C"
