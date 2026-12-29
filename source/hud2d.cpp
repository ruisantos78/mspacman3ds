#include "hud2d.hpp"
#include "world.hpp"
#include "player.hpp"
#include <cstdio>
#include <cmath>

namespace {

struct BtnRect { float x, y, w, h; MenuAction act; };

int getButtons(GameState state, BtnRect* out) {
    if (state == STATE_MENU) {
        out[0] = {40, 120, 240, 28, MACT_START_GAME};
        out[1] = {40, 154, 240, 28, MACT_OPEN_OPTIONS};
        out[2] = {40, 188, 240, 28, MACT_EXIT_APP};
        return 3;
    } else if (state == STATE_OPTIONS) {
        out[0] = {36, 58,  248, 30, MACT_TOGGLE_LANG};
        out[1] = {36, 94,  248, 30, MACT_TOGGLE_SOUND};
        out[2] = {36, 130, 248, 30, MACT_TOGGLE_MINIMAP};
        out[3] = {36, 174, 248, 32, MACT_CLOSE_OPTIONS};
        return 4;
    } else if (state == STATE_PAUSED) {
        out[0] = {44, 60,  232, 30, MACT_RESUME};
        out[1] = {44, 96,  232, 30, MACT_OPEN_OPTIONS};
        out[2] = {44, 132, 232, 30, MACT_RESTART};
        out[3] = {44, 168, 232, 30, MACT_MAIN_MENU};
        return 4;
    } else if (state == STATE_GAMEOVER) {
        out[0] = {40, 158, 240, 30, MACT_RESTART};
        out[1] = {40, 194, 240, 30, MACT_MAIN_MENU};
        return 2;
    }
    return 0;
}

const char* fruitName(int rack, bool en) {
    static const char* namesEn[4] = {"CHERRY", "STRAWBERRY", "ORANGE", "APPLE"};
    static const char* namesPt[4] = {"CEREJA", "MORANGO", "LARANJA", "MACA"};
    return en ? namesEn[rack & 3] : namesPt[rack & 3];
}

} // namespace

bool HUD2D::init() {
    C2D_Prepare();
    m_targetBottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    if (!m_targetBottom) return false;
    m_textBuf = C2D_TextBufNew(4096);
    return m_textBuf != nullptr;
}

void HUD2D::shutdown() {
    if (m_textBuf) {
        C2D_TextBufDelete(m_textBuf);
        m_textBuf = nullptr;
    }
}

int HUD2D::getMenuItemCount(GameState state) {
    BtnRect dummy[6];
    return getButtons(state, dummy);
}

MenuAction HUD2D::handleMenuInput(GameState state, const InputState& in, int& menuIndex,
                                  bool fromPause, bool& touchTriggered) {
    (void)fromPause;
    touchTriggered = false;
    BtnRect btns[6];
    int n = getButtons(state, btns);
    if (n == 0) return MACT_NONE;

    if (menuIndex < 0) menuIndex = 0;
    if (menuIndex >= n) menuIndex = n - 1;

    if (in.navUp || in.navLeft) {
        menuIndex = (menuIndex - 1 + n) % n;
    } else if (in.navDown || in.navRight) {
        menuIndex = (menuIndex + 1) % n;
    }

    if (in.touchJustDown) {
        for (int i = 0; i < n; i++) {
            const auto& b = btns[i];
            if (in.touchX >= b.x && in.touchX <= b.x + b.w &&
                in.touchY >= b.y && in.touchY <= b.y + b.h) {
                menuIndex = i;
                touchTriggered = true;
                return b.act;
            }
        }
    }

    if (in.backJustPressed) {
        if (state == STATE_OPTIONS) return MACT_CLOSE_OPTIONS;
        if (state == STATE_PAUSED) return MACT_RESUME;
    }
    if (in.pauseJustPressed) {
        if (state == STATE_PAUSED) return MACT_RESUME;
        if (state == STATE_MENU) return MACT_START_GAME;
        if (state == STATE_GAMEOVER) return MACT_RESTART;
    }
    if (in.actionJustPressed) {
        return btns[menuIndex].act;
    }
    return MACT_NONE;
}

void HUD2D::drawRect(float x, float y, float w, float h, u32 color) {
    C2D_DrawRectSolid(x, y, 0.0f, w, h, color);
}

void HUD2D::drawBorderedBox(float x, float y, float w, float h, u32 fill, u32 border, float thick) {
    drawRect(x, y, w, h, border);
    drawRect(x + thick, y + thick, w - thick * 2, h - thick * 2, fill);
}

void HUD2D::drawText(const char* str, float x, float y, float scale, u32 color, u32 flags) {
    C2D_Text t;
    C2D_TextParse(&t, m_textBuf, str);
    C2D_TextOptimize(&t);
    C2D_DrawText(&t, flags | C2D_WithColor, x, y, 0.5f, scale, scale, color);
}

void HUD2D::drawButton(float x, float y, float w, float h, const char* label,
                       bool selected, u32 accentColor) {
    u32 fill = selected ? C2D_Color32(74, 30, 64, 255) : C2D_Color32(18, 16, 36, 255);
    u32 bdr  = selected ? accentColor : C2D_Color32(120, 90, 150, 255);
    u32 txt  = selected ? C2D_Color32(255, 230, 120, 255) : C2D_Color32(220, 225, 245, 255);
    drawBorderedBox(x, y, w, h, fill, bdr, selected ? 2.0f : 1.0f);
    drawText(label, x + w * 0.5f, y + (h - 15.0f) * 0.5f, 0.50f, txt, C2D_AlignCenter);
}

void HUD2D::drawPacIcon(float x, float y, float size) {
    u32 yellow = C2D_Color32(255, 215, 0, 255);
    u32 bg = C2D_Color32(8, 6, 22, 255);
    drawRect(x, y + size * 0.15f, size, size * 0.7f, yellow);
    drawRect(x + size * 0.1f, y, size * 0.8f, size * 0.15f, yellow);
    drawRect(x + size * 0.1f, y + size * 0.85f, size * 0.8f, size * 0.15f, yellow);
    // Mouth wedge
    drawRect(x + size * 0.55f, y + size * 0.35f, size * 0.45f, size * 0.3f, bg);
}

void HUD2D::renderBottomScreen(GameState state, const World& world, const Player& player,
                               const Settings& settings, float slider3D, int menuIndex,
                               bool fromPause) {
    (void)fromPause;
    C2D_TargetClear(m_targetBottom, C2D_Color32(6, 5, 18, 255));
    C2D_Prepare();
    C2D_SceneBegin(m_targetBottom);
    C2D_TextBufClear(m_textBuf);

    for (int y = 0; y < BOT_SCREEN_H; y += 4) {
        drawRect(0, (float)y, BOT_SCREEN_W, 1, C2D_Color32(40, 30, 80, 60));
    }

    switch (state) {
        case STATE_MENU:     renderMenu(settings, menuIndex); break;
        case STATE_OPTIONS:  renderOptions(settings, menuIndex); break;
        case STATE_PLAYING:  renderPlayingHUD(world, player, settings, slider3D); break;
        case STATE_PAUSED:   renderPaused(settings, menuIndex); break;
        case STATE_GAMEOVER: renderGameOver(player, settings, menuIndex); break;
    }

    C2D_Flush();
}

void HUD2D::renderMenu(const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(10, 10, 300, 220, C2D_Color32(12, 8, 28, 245), C2D_Color32(255, 120, 180, 255), 2.0f);

    drawText("MS PAC-MAN 3DS", 160, 18, 0.85f, C2D_Color32(255, 215, 0, 255), C2D_AlignCenter);
    drawText(en ? "FIRST-PERSON VOXEL MAZE" : "LABIRINTO VOXEL EM 1A PESSOA",
             160, 44, 0.40f, C2D_Color32(255, 150, 205, 255), C2D_AlignCenter);

    char rec[48];
    snprintf(rec, sizeof(rec), en ? "HIGH SCORE: %06u" : "RECORDE: %06u", (unsigned)settings.highScore);
    drawText(rec, 160, 62, 0.45f, C2D_Color32(255, 190, 220, 255), C2D_AlignCenter);

    drawBorderedBox(24, 80, 272, 34, C2D_Color32(8, 8, 24, 255), C2D_Color32(90, 90, 190, 255), 1.0f);
    drawText(en ? "D-Pad: Up=Fwd Down=Back Left/Right=Turn"
                : "D-Pad: Cima=Frente Baixo=Tras Esq/Dir=Virar",
             160, 84, 0.34f, C2D_Color32(200, 215, 255, 255), C2D_AlignCenter);
    drawText(en ? "Eat every dot! Power dots scare ghosts | Y: Map"
                : "Coma todos os pontos! Power assusta fantasmas | Y: Mapa",
             160, 97, 0.34f, C2D_Color32(180, 200, 255, 255), C2D_AlignCenter);

    u32 gold = C2D_Color32(255, 215, 0, 255);
    drawButton(40, 120, 240, 28, en ? "START GAME" : "INICIAR JOGO", menuIndex == 0, gold);
    drawButton(40, 154, 240, 28, en ? "OPTIONS" : "OPCOES", menuIndex == 1, gold);
    drawButton(40, 188, 240, 28, en ? "EXIT" : "SAIR", menuIndex == 2, C2D_Color32(240, 110, 110, 255));
}

void HUD2D::renderOptions(const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(14, 14, 292, 212, C2D_Color32(12, 8, 28, 245), C2D_Color32(255, 120, 180, 255), 2.0f);
    drawText(en ? "OPTIONS" : "OPCOES", 160, 24, 0.72f, C2D_Color32(255, 215, 0, 255), C2D_AlignCenter);

    u32 gold = C2D_Color32(255, 215, 0, 255);
    drawButton(36, 58,  248, 30, en ? "LANGUAGE: ENGLISH" : "IDIOMA: PORTUGUES", menuIndex == 0, gold);
    drawButton(36, 94,  248, 30,
               settings.soundEnabled ? (en ? "SOUND: ON" : "SOM: LIGADO") : (en ? "SOUND: OFF" : "SOM: DESLIGADO"),
               menuIndex == 1, gold);
    drawButton(36, 130, 248, 30,
               settings.minimapEnabled ? (en ? "MINIMAP: ON" : "MINIMAPA: LIGADO") : (en ? "MINIMAP: OFF" : "MINIMAPA: DESLIGADO"),
               menuIndex == 2, gold);
    drawButton(36, 174, 248, 32, en ? "BACK" : "VOLTAR", menuIndex == 3, C2D_Color32(255, 150, 205, 255));
}

void HUD2D::drawMinimap(float x, float y, float w, float h, const World& world, const Player& player) {
    float cellW = w / (float)MAZE_WIDTH;
    float cellH = h / (float)MAZE_HEIGHT;
    float cell = cellW < cellH ? cellW : cellH;
    float ox = x + (w - cell * (float)MAZE_WIDTH) * 0.5f;
    float oy = y + (h - cell * (float)MAZE_HEIGHT) * 0.5f;

    drawBorderedBox(ox - 3, oy - 3, cell * MAZE_WIDTH + 6, cell * MAZE_HEIGHT + 6,
                    C2D_Color32(4, 4, 14, 255), C2D_Color32(255, 150, 205, 255), 1.0f);

    u32 wallCol = C2D_Color32(240, 130, 115, 255);
    u32 dotCol = C2D_Color32(255, 225, 130, 255);
    u32 powerCol = C2D_Color32(255, 200, 30, 255);
    bool powerOn = sinf(world.time * 6.0f) > -0.2f;

    for (int r = 0; r < MAZE_HEIGHT; r++) {
        for (int c = 0; c < MAZE_WIDTH; c++) {
            float px = ox + (float)c * cell;
            float py = oy + (float)r * cell;
            char ch = world.cellAt(c, r);
            if (ch == '#') {
                drawRect(px, py, cell, cell, wallCol);
            } else if (ch == '-') {
                drawRect(px, py + cell * 0.35f, cell, cell * 0.3f, C2D_Color32(255, 140, 190, 255));
            } else {
                PelletType pt = world.pelletAt(c, r);
                if (pt == PELLET_SMALL) {
                    drawRect(px + cell * 0.32f, py + cell * 0.32f, cell * 0.36f, cell * 0.36f, dotCol);
                } else if (pt == PELLET_POWER && powerOn) {
                    drawRect(px + cell * 0.18f, py + cell * 0.18f, cell * 0.64f, cell * 0.64f, powerCol);
                }
            }
        }
    }

    if (world.fruitActive) {
        float fx = ox + (world.fruitX / MAZE_CELL_SIZE) * cell;
        float fy = oy + (world.fruitZ / MAZE_CELL_SIZE) * cell;
        drawRect(fx - 3, fy - 3, 6, 6, C2D_Color32(255, 40, 70, 255));
    }

    static const u32 ghostCols[4] = {
        C2D_Color32(255, 40, 40, 255), C2D_Color32(255, 170, 210, 255),
        C2D_Color32(40, 220, 255, 255), C2D_Color32(255, 160, 40, 255),
    };
    bool frightened = player.frightenedTimer > 0.0f;
    for (const auto& g : world.ghosts) {
        if (!g.active) continue;
        float gx = ox + (g.x / MAZE_CELL_SIZE) * cell;
        float gy = oy + (g.z / MAZE_CELL_SIZE) * cell;
        u32 col = ghostCols[g.id & 3];
        if (g.state == GHOST_EATEN || g.state == GHOST_ENTERING) col = C2D_Color32(255, 255, 255, 255);
        else if (frightened && g.state == GHOST_NORMAL) col = C2D_Color32(50, 60, 255, 255);
        drawRect(gx - 2.5f, gy - 2.5f, 5, 5, col);
    }

    float px2 = ox + (player.x / MAZE_CELL_SIZE) * cell;
    float py2 = oy + (player.z / MAZE_CELL_SIZE) * cell;
    drawRect(px2 - 3, py2 - 3, 6, 6, C2D_Color32(255, 215, 0, 255));
    float fx = -sinf(player.camYaw), fz = -cosf(player.camYaw);
    drawRect(px2 + fx * 5.0f - 1, py2 + fz * 5.0f - 1, 2, 2, C2D_Color32(255, 215, 0, 255));
}

void HUD2D::renderPlayingHUD(const World& world, const Player& player,
                             const Settings& settings, float slider3D) {
    (void)slider3D;
    bool en = (settings.lang == LANG_EN);
    char buf[64];

    drawBorderedBox(6, 6, 108, 228, C2D_Color32(10, 8, 26, 240), C2D_Color32(255, 150, 205, 255), 1.0f);

    drawText(en ? "SCORE" : "PONTOS", 12, 12, 0.38f, C2D_Color32(255, 150, 205, 255));
    snprintf(buf, sizeof(buf), "%06d", (int)player.score);
    drawText(buf, 12, 24, 0.52f, C2D_Color32(255, 215, 0, 255));

    drawText(en ? "RECORD" : "RECORDE", 12, 48, 0.38f, C2D_Color32(255, 150, 205, 255));
    uint32_t rec = settings.highScore > (uint32_t)player.score ? settings.highScore : (uint32_t)player.score;
    snprintf(buf, sizeof(buf), "%06u", (unsigned)rec);
    drawText(buf, 12, 60, 0.44f, C2D_Color32(255, 190, 220, 255));

    snprintf(buf, sizeof(buf), en ? "LEVEL %d" : "FASE %d", world.level);
    drawText(buf, 12, 84, 0.44f, C2D_Color32(160, 220, 255, 255));
    snprintf(buf, sizeof(buf), en ? "RACK %d/4" : "TELA %d/4", (world.rack & 3) + 1);
    drawText(buf, 12, 100, 0.40f, C2D_Color32(160, 220, 255, 255));

    snprintf(buf, sizeof(buf), en ? "DOTS %d" : "PONTOS %d", world.pelletsRemaining);
    drawText(buf, 12, 118, 0.40f, C2D_Color32(255, 235, 200, 255));

    drawText(en ? "LIVES" : "VIDAS", 12, 138, 0.38f, C2D_Color32(255, 150, 205, 255));
    for (int i = 0; i < player.lives && i < 6; i++) {
        drawPacIcon(14.0f + (float)i * 16.0f, 152.0f, 12.0f);
    }
    if (player.lives <= 0) drawText("0", 14, 152, 0.5f, C2D_Color32(255, 215, 0, 255));

    // Frightened timer bar
    if (player.frightenedTimer > 0.0f && world.frightenedDuration > 0.0f) {
        float frac = clampf(player.frightenedTimer / world.frightenedDuration, 0.0f, 1.0f);
        bool flash = player.frightenedTimer < 2.0f && sinf(world.time * 12.0f) > 0.0f;
        drawText(en ? "POWER!" : "PODER!", 12, 174, 0.40f,
                 flash ? C2D_Color32(255, 255, 255, 255) : C2D_Color32(120, 160, 255, 255));
        drawRect(12, 188, 88, 6, C2D_Color32(30, 30, 60, 255));
        drawRect(12, 188, 88 * frac, 6, C2D_Color32(80, 120, 255, 255));
    }

    // Fruit / ghost chain popups
    if (world.fruitScoreTimer > 0.0f) {
        snprintf(buf, sizeof(buf), "+%d %s", world.lastFruitPoints, fruitName(world.rack, en));
        drawText(buf, 12, 200, 0.40f, C2D_Color32(255, 90, 110, 255));
    } else if (player.lastEatTimer > 0.0f) {
        snprintf(buf, sizeof(buf), "%s +%d", en ? "GHOST" : "FANTASMA", player.lastEatPoints);
        drawText(buf, 12, 200, 0.40f, C2D_Color32(120, 190, 255, 255));
    }

    if (settings.minimapEnabled) {
        drawMinimap(118, 8, 196, 224, world, player);
    } else {
        drawText(en ? "MINIMAP OFF" : "MINIMAPA OFF", 150, 60, 0.5f, C2D_Color32(160, 180, 255, 255), C2D_AlignCenter);
        drawText(en ? "Press Y for map" : "Aperte Y para o mapa", 215, 92, 0.42f, C2D_Color32(200, 215, 255, 255), C2D_AlignCenter);
        if (world.fruitActive) {
            snprintf(buf, sizeof(buf), "%s +%d", fruitName(world.rack, en), world.fruitPoints);
            drawText(buf, 215, 120, 0.48f, C2D_Color32(255, 90, 110, 255), C2D_AlignCenter);
        }
    }

    // Centre announcements
    if (world.phase == PHASE_READY) {
        if (sinf(world.time * 5.0f) > -0.4f) {
            drawText(en ? "READY!" : "PREPARAR!", 160, 104, 0.95f, C2D_Color32(255, 215, 0, 255), C2D_AlignCenter);
        }
    } else if (world.phase == PHASE_DYING) {
        drawText(en ? "CAUGHT!" : "PEGA!", 160, 104, 0.95f, C2D_Color32(255, 80, 80, 255), C2D_AlignCenter);
    } else if (world.phase == PHASE_LEVEL_CLEAR) {
        drawText(en ? "LEVEL CLEAR!" : "FASE LIMPA!", 160, 104, 0.80f, C2D_Color32(120, 255, 170, 255), C2D_AlignCenter);
    }
}

void HUD2D::renderPaused(const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(10, 10, 300, 220, C2D_Color32(12, 8, 28, 245), C2D_Color32(255, 150, 205, 255), 2.0f);
    drawText(en ? "PAUSED" : "PAUSADO", 160, 18, 0.85f, C2D_Color32(255, 215, 0, 255), C2D_AlignCenter);
    u32 gold = C2D_Color32(255, 215, 0, 255);
    drawButton(44, 60, 232, 30, en ? "RESUME" : "CONTINUAR", menuIndex == 0, gold);
    drawButton(44, 96, 232, 30, en ? "OPTIONS" : "OPCOES", menuIndex == 1, gold);
    drawButton(44, 132, 232, 30, en ? "RESTART" : "RECOMECAR", menuIndex == 2, gold);
    drawButton(44, 168, 232, 30, en ? "MAIN MENU" : "MENU PRINCIPAL", menuIndex == 3, C2D_Color32(255, 150, 205, 255));
}

void HUD2D::renderGameOver(const Player& player, const Settings& settings, int menuIndex) {
    bool en = (settings.lang == LANG_EN);
    drawBorderedBox(10, 10, 300, 220, C2D_Color32(20, 6, 10, 245), C2D_Color32(255, 90, 90, 255), 2.0f);
    drawText(en ? "GAME OVER" : "FIM DE JOGO", 160, 22, 0.90f, C2D_Color32(255, 90, 90, 255), C2D_AlignCenter);

    char buf[64];
    snprintf(buf, sizeof(buf), en ? "SCORE: %06d" : "PONTOS: %06d", (int)player.score);
    drawText(buf, 160, 56, 0.55f, C2D_Color32(255, 215, 0, 255), C2D_AlignCenter);
    if (player.newRecord) {
        drawText(en ? "NEW RECORD!" : "NOVO RECORDE!", 160, 82, 0.55f, C2D_Color32(120, 255, 170, 255), C2D_AlignCenter);
    } else {
        snprintf(buf, sizeof(buf), en ? "RECORD: %06u" : "RECORDE: %06u", (unsigned)settings.highScore);
        drawText(buf, 160, 82, 0.45f, C2D_Color32(255, 190, 220, 255), C2D_AlignCenter);
    }

    u32 gold = C2D_Color32(255, 215, 0, 255);
    drawButton(40, 158, 240, 30, en ? "PLAY AGAIN" : "JOGAR DE NOVO", menuIndex == 0, gold);
    drawButton(40, 194, 240, 30, en ? "MAIN MENU" : "MENU PRINCIPAL", menuIndex == 1, C2D_Color32(255, 150, 205, 255));
}
