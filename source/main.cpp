#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <cstdio>
#include <cmath>
#include "types.hpp"
#include "world.hpp"
#include "player.hpp"
#include "audio.hpp"
#include "renderer3d.hpp"
#include "hud2d.hpp"

// Global audio system referenced by player.cpp
AudioSystem g_audio;

static World      g_world;
static Player     g_player;
static Renderer3D g_renderer;
static HUD2D      g_hud;
static Settings   g_settings;

static uint32_t loadHighScore() {
    FILE* f = fopen("sdmc:/3ds/mspacman3ds/highscore.bin", "rb");
    if (!f) return 0;
    uint32_t hs = 0;
    if (fread(&hs, sizeof(hs), 1, f) != 1) hs = 0;
    fclose(f);
    return hs;
}

static void saveHighScore() {
    if (g_player.score <= 0 || (uint32_t)g_player.score <= g_settings.highScore) return;
    g_settings.highScore = (uint32_t)g_player.score;
    FILE* f = fopen("sdmc:/3ds/mspacman3ds/highscore.bin", "wb");
    if (!f) return;
    fwrite(&g_settings.highScore, sizeof(g_settings.highScore), 1, f);
    fclose(f);
}

static InputState readInputs() {
    hidScanInput();
    u32 kDown = hidKeysDown();
    u32 kHeld = hidKeysHeld();

    circlePosition circle;
    hidCircleRead(&circle);

    touchPosition touch;
    hidTouchRead(&touch);

    InputState in;
    in.circleX = clampf((float)circle.dx / 140.0f, -1.0f, 1.0f);
    in.circleY = clampf((float)circle.dy / 140.0f, -1.0f, 1.0f);

    // Cardinal steering (held)
    in.wantUp    = (kHeld & KEY_DUP)    != 0;
    in.wantDown  = (kHeld & KEY_DDOWN)  != 0;
    in.wantLeft  = (kHeld & KEY_DLEFT)  != 0;
    in.wantRight = (kHeld & KEY_DRIGHT) != 0;
    in.moveForward  = in.wantUp;
    in.moveBackward = in.wantDown;

    in.actionPressed     = (kHeld & (KEY_A | KEY_B)) != 0;
    in.actionJustPressed = (kDown & (KEY_A | KEY_B)) != 0;
    in.backJustPressed   = (kDown & KEY_B) != 0;
    in.turnJustPressed   = (kDown & (KEY_X | KEY_L)) != 0;
    in.pauseJustPressed  = (kDown & KEY_START) != 0;
    in.muteJustPressed   = (kDown & KEY_SELECT) != 0;
    in.minimapJustPressed= (kDown & KEY_Y) != 0;
    in.peekHeld          = (kHeld & KEY_R) != 0;

    // Menu navigation (edge-triggered with D-Pad or Circle Pad)
    static bool prevPadUp = false, prevPadDown = false;
    bool padUp   = (circle.dy >  80);
    bool padDown = (circle.dy < -80);
    in.navUp    = (kDown & KEY_DUP)    != 0 || (padUp && !prevPadUp);
    in.navDown  = (kDown & KEY_DDOWN)  != 0 || (padDown && !prevPadDown);
    in.navLeft  = (kDown & KEY_DLEFT)  != 0;
    in.navRight = (kDown & KEY_DRIGHT) != 0;
    prevPadUp = padUp;
    prevPadDown = padDown;

    in.touchDown     = (kHeld & KEY_TOUCH) != 0;
    in.touchJustDown = (kDown & KEY_TOUCH) != 0;
    in.touchX = touch.px;
    in.touchY = touch.py;
    return in;
}

static void startFreshRun() {
    g_player.reset();
    g_world.fullReset();
    g_world.resetPositions(g_player);
}

int main() {
    gfxInitDefault();
    gfxSet3D(true);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);

    g_settings.lang = LANG_EN;
    g_settings.soundEnabled = true;
    g_settings.minimapEnabled = true;
    g_settings.highScore = loadHighScore();

    g_audio.init();
    g_audio.setEnabled(g_settings.soundEnabled);

    if (!g_renderer.init()) {
        g_audio.shutdown();
        C2D_Fini();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    if (!g_hud.init()) {
        g_renderer.shutdown();
        g_audio.shutdown();
        C2D_Fini();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    g_world.init();
    g_player.reset();
    g_world.resetPositions(g_player);

    GameState state = STATE_MENU;
    bool optionsFromPause = false;
    int menuIndex = 0;
    bool shouldExit = false;

    u64 lastTickMs = osGetTime();

    while (aptMainLoop() && !shouldExit) {
        u64 nowMs = osGetTime();
        float delta = (float)(nowMs - lastTickMs) * 0.001f;
        lastTickMs = nowMs;
        if (delta < 0.0f) delta = 0.0f;
        if (delta > 0.08f) delta = 0.08f;

        InputState in = readInputs();

        if (in.muteJustPressed) {
            g_settings.soundEnabled = !g_settings.soundEnabled;
            g_audio.setEnabled(g_settings.soundEnabled);
        }
        if (state == STATE_PLAYING && in.minimapJustPressed) {
            g_settings.minimapEnabled = !g_settings.minimapEnabled;
        }

        if (state == STATE_PLAYING) {
            if (in.pauseJustPressed) {
                g_audio.setFrightenedMusic(false, 1.0f);
                state = STATE_PAUSED;
                menuIndex = 0;
            } else {
                g_player.update(delta, in, g_world, g_settings);
                g_world.update(delta, g_player);

                if (g_player.isGameOver) {
                    g_player.newRecord = (uint32_t)g_player.score > g_settings.highScore;
                    saveHighScore();
                    state = STATE_GAMEOVER;
                    menuIndex = 0;
                }
            }
        } else {
            if (state == STATE_MENU) {
                // Living attract-mode backdrop: slow pan from the spawn point
                g_player.yaw += delta * 0.18f;
                g_player.camYaw = g_player.yaw;
                g_world.update(delta * 0.7f, g_player);
            }

            bool touchTriggered = false;
            MenuAction act = g_hud.handleMenuInput(state, in, menuIndex, optionsFromPause, touchTriggered);
            if (act == MACT_NONE && (in.navUp || in.navDown || in.navLeft || in.navRight)) {
                g_audio.playClick();
            }
            switch (act) {
                case MACT_START_GAME:
                    startFreshRun();
                    g_audio.playStart();
                    state = STATE_PLAYING;
                    break;
                case MACT_OPEN_OPTIONS:
                    optionsFromPause = (state == STATE_PAUSED);
                    state = STATE_OPTIONS;
                    menuIndex = 0;
                    g_audio.playClick();
                    break;
                case MACT_CLOSE_OPTIONS:
                    state = optionsFromPause ? STATE_PAUSED : STATE_MENU;
                    menuIndex = 0;
                    g_audio.playSelect();
                    break;
                case MACT_RESUME:
                    state = STATE_PLAYING;
                    g_audio.playSelect();
                    break;
                case MACT_RESTART:
                    startFreshRun();
                    g_audio.playStart();
                    state = STATE_PLAYING;
                    break;
                case MACT_MAIN_MENU:
                    startFreshRun();
                    state = STATE_MENU;
                    menuIndex = 0;
                    break;
                case MACT_TOGGLE_LANG:
                    g_settings.lang = (g_settings.lang == LANG_PT) ? LANG_EN : LANG_PT;
                    g_audio.playClick();
                    break;
                case MACT_TOGGLE_SOUND:
                    g_settings.soundEnabled = !g_settings.soundEnabled;
                    g_audio.setEnabled(g_settings.soundEnabled);
                    break;
                case MACT_TOGGLE_MINIMAP:
                    g_settings.minimapEnabled = !g_settings.minimapEnabled;
                    g_audio.playClick();
                    break;
                case MACT_EXIT_APP:
                    shouldExit = true;
                    break;
                default:
                    break;
            }
        }

        float slider3D = osGet3DSliderState();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
            g_renderer.renderTopScreen(g_world, g_player, slider3D);
            g_hud.renderBottomScreen(state, g_world, g_player, g_settings, slider3D, menuIndex, optionsFromPause);
        C3D_FrameEnd(0);
    }

    saveHighScore();
    g_hud.shutdown();
    g_renderer.shutdown();
    g_audio.shutdown();
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}
