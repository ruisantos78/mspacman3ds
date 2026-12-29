#include "world.hpp"
#include "player.hpp"
#include <cmath>
#include <cstring>
#include <climits>

float World::rand01() {
    uint32_t x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = x;
    return (x & 0xFFFFFF) / (float)0x1000000;
}

int World::randInt(int n) {
    if (n <= 1) return 0;
    int v = (int)(rand01() * (float)n);
    return v < n ? v : n - 1;
}

float World::playerSpeed() const {
    int lv = level - 1;
    if (lv > 5) lv = 5;
    return 10.8f + (float)lv * 0.3f;
}

float World::ghostSpeedBase() const {
    int lv = level - 1;
    if (lv > 5) lv = 5;
    return 8.8f + (float)lv * 0.5f;
}

float World::frightenedDurationForLevel() const {
    float d = 6.5f - (float)(level - 1) * 0.7f;
    return d < 2.0f ? 2.0f : d;
}

int World::fruitPointsForRack(int rackIndex) {
    static const int pts[4] = {100, 300, 500, 700}; // cherry, strawberry, orange, apple
    return pts[rackIndex & 3];
}

void World::init() {
    level = 1;
    rngState = 0x13579BDFu;
    time = 0.0f;
    loadRack(0);
    phase = PHASE_READY;
    phaseTimer = 2.0f;
    phaseElapsed = 0.0f;
}

void World::fullReset() {
    level = 1;
    rngState = 0x13579BDFu;
    time = 0.0f;
    loadRack(0);
    phase = PHASE_READY;
    phaseTimer = 2.0f;
    phaseElapsed = 0.0f;
}

void World::loadRack(int rackIndex) {
    rack = rackIndex & 3;
    pelletsRemaining = 0;
    for (int r = 0; r < MAZE_HEIGHT; r++) {
        for (int c = 0; c < MAZE_WIDTH; c++) {
            char ch = mazeCellChar(rack, c, r);
            uint8_t t = PELLET_NONE;
            if (ch == '.') t = PELLET_SMALL;
            else if (ch == 'o') t = PELLET_POWER;
            pelletTypeArr[r][c] = t;
            pelletAliveArr[r][c] = (t != PELLET_NONE);
            if (t != PELLET_NONE) pelletsRemaining++;
        }
    }
    pelletsTotal = pelletsRemaining;
    pelletsEatenLevel = 0;
    fruitActive = false;
    fruitSpawned[0] = false;
    fruitSpawned[1] = false;
    fruitScoreTimer = 0.0f;
    lastFruitPoints = 0;
    scatterMode = true;
    modeIndex = 0;
    modeTimer = 7.0f;
    freezeTimer = 0.0f;
    frightenedDuration = frightenedDurationForLevel();
}

void World::resetPositions(Player& player) {
    player.x = SPAWN_X;
    player.z = SPAWN_Z;
    player.dir = DIR_LEFT;
    player.wantDir = DIR_LEFT;
    player.facingDir = DIR_LEFT;
    player.yaw = yawForDir(DIR_LEFT);
    player.camYaw = player.yaw;
    player.moving = false;
    player.isDead = false;
    player.frightenedTimer = 0.0f;
    player.ghostChain = 0;
    player.animTime = 0.0f;
    player.bobPhase = 0.0f;
    player.bobY = 0.0f;
    player.lastDecideCol = -999;
    player.lastDecideRow = -999;
    player.lastDecideDir = -1;
    player.prevRelFwd = false;
    player.prevRelBack = false;
    player.prevRelLeft = false;
    player.prevRelRight = false;

    static const float penX[4] = {HOUSE_CENTRE_X, HOUSE_CENTRE_X, 37.5f, 46.5f};
    static const float releaseT[4] = {0.0f, 1.0f, 4.0f, 8.0f};
    for (int i = 0; i < 4; i++) {
        GhostInstance& g = ghosts[i];
        g.active = true;
        g.id = i;
        g.baseX = penX[i];
        g.baseZ = HOUSE_CENTRE_Z;
        g.x = penX[i];
        g.z = HOUSE_CENTRE_Z;
        g.bobPhase = (float)i * 1.3f;
        g.exitStage = 0;
        g.forceReverse = false;
        g.inTunnel = false;
        g.distAlong = 0.0f;
        if (i == 0) {
            // Blinky starts just above the house door
            g.state = GHOST_NORMAL;
            g.tileCol = 13;
            g.tileRow = 11;
            g.dir = DIR_LEFT;
            g.faceDir = DIR_LEFT;
            g.distAlong = -1.5f; // x sits on the col13/14 boundary (42.0)
            g.x = HOUSE_CENTRE_X;
            g.z = 11.5f * MAZE_CELL_SIZE;
            g.releaseTimer = 0.0f;
        } else {
            g.state = GHOST_IN_PEN;
            g.tileCol = (int)(penX[i] / MAZE_CELL_SIZE);
            g.tileRow = 14;
            g.dir = DIR_UP;
            g.faceDir = DIR_UP;
            g.releaseTimer = releaseT[i];
        }
    }

    scatterMode = true;
    modeIndex = 0;
    modeTimer = 7.0f;
    freezeTimer = 0.0f;
    phase = PHASE_READY;
    phaseTimer = 2.0f;
    phaseElapsed = 0.0f;
}

void World::startDying() {
    phase = PHASE_DYING;
    phaseTimer = 1.8f;
    phaseElapsed = 0.0f;
}

void World::startLevelClear() {
    phase = PHASE_LEVEL_CLEAR;
    phaseTimer = 2.5f;
    phaseElapsed = 0.0f;
    fruitActive = false;
}

void World::reverseGhosts() {
    for (auto& g : ghosts) {
        if (g.active && g.state == GHOST_NORMAL) g.forceReverse = true;
    }
}

char World::cellAt(int col, int row) const {
    return mazeCellChar(rack, col, row);
}

static int wrapCol(int col) {
    int c = col % MAZE_WIDTH;
    return c < 0 ? c + MAZE_WIDTH : c;
}

bool World::isOpenForPlayer(int col, int row) const {
    if (row < 0 || row >= MAZE_HEIGHT) return false;
    if (row == TUNNEL_ROW_I) col = wrapCol(col);
    else if (col < 0 || col >= MAZE_WIDTH) return false;
    char ch = mazeCellChar(rack, col, row);
    return ch != '#' && ch != '-';
}

bool World::isOpenForGhost(int col, int row) const {
    return isOpenForPlayer(col, row); // door stays closed to roaming ghosts
}

PelletType World::pelletAt(int col, int row) const {
    if (col < 0 || col >= MAZE_WIDTH || row < 0 || row >= MAZE_HEIGHT) return PELLET_NONE;
    if (!pelletAliveArr[row][col]) return PELLET_NONE;
    return (PelletType)pelletTypeArr[row][col];
}

void World::tileOf(float x, float z, int& col, int& row) const {
    int c = (int)floorf(x / MAZE_CELL_SIZE);
    int r = (int)floorf(z / MAZE_CELL_SIZE);
    col = wrapCol(c);
    row = r < 0 ? 0 : (r >= MAZE_HEIGHT ? MAZE_HEIGHT - 1 : r);
}

bool World::collectAt(float x, float z, PelletType& outType) {
    int c, r;
    tileOf(x, z, c, r);
    if (!pelletAliveArr[r][c]) {
        outType = PELLET_NONE;
        return false;
    }
    outType = (PelletType)pelletTypeArr[r][c];
    pelletAliveArr[r][c] = false;
    pelletsRemaining--;
    pelletsEatenLevel++;
    return true;
}

void World::advanceMode() {
    modeIndex++;
    static const float durations[8] = {7.0f, 20.0f, 7.0f, 20.0f, 5.0f, 20.0f, 3.0f, 1.0e9f};
    int idx = modeIndex > 7 ? 7 : modeIndex;
    scatterMode = (modeIndex % 2 == 0);
    modeTimer = durations[idx];
    reverseGhosts();
}

void World::updatePenBob(float delta) {
    for (auto& g : ghosts) {
        if (!g.active || g.state != GHOST_IN_PEN) continue;
        g.bobPhase += delta;
        g.x = g.baseX;
        g.z = g.baseZ + sinf(g.bobPhase * 4.0f) * 0.4f;
        g.faceDir = DIR_UP;
    }
}

void World::update(float delta, Player& player) {
    time += delta;
    if (fruitScoreTimer > 0.0f) fruitScoreTimer -= delta;
    phaseElapsed += delta;

    switch (phase) {
        case PHASE_READY:
            updatePenBob(delta);
            phaseTimer -= delta;
            if (phaseTimer <= 0.0f) {
                phase = PHASE_PLAYING;
                phaseElapsed = 0.0f;
            }
            break;

        case PHASE_PLAYING: {
            if (freezeTimer > 0.0f) {
                freezeTimer -= delta;
                break;
            }
            if (player.frightenedTimer <= 0.0f) {
                modeTimer -= delta;
                if (modeTimer < 0.0f) advanceMode();
            }
            updateGhosts(delta, player);

            if (!fruitActive && !fruitSpawned[0] && pelletsEatenLevel >= 70) {
                spawnFruit();
                fruitSpawned[0] = true;
            } else if (!fruitActive && !fruitSpawned[1] && pelletsEatenLevel >= 170) {
                spawnFruit();
                fruitSpawned[1] = true;
            }
            if (fruitActive) {
                fruitX -= 6.0f * delta;
                if (fruitX < 1.5f * MAZE_CELL_SIZE) fruitActive = false;
            }
            break;
        }

        case PHASE_DYING:
            phaseTimer -= delta;
            if (phaseTimer <= 0.0f) {
                if (player.lives <= 0) {
                    player.isGameOver = true;
                    player.isDead = false;
                    phase = PHASE_PLAYING;
                    phaseElapsed = 0.0f;
                } else {
                    resetPositions(player);
                }
            }
            break;

        case PHASE_LEVEL_CLEAR:
            phaseTimer -= delta;
            if (phaseTimer <= 0.0f) {
                level++;
                loadRack(rack + 1);
                resetPositions(player);
            }
            break;
    }
}

void World::spawnFruit() {
    fruitActive = true;
    fruitX = FRUIT_SPAWN_X;
    fruitZ = FRUIT_Z;
    fruitPoints = fruitPointsForRack(rack);
}

bool World::moveTowards(GhostInstance& g, float tx, float tz, float speed, float delta) {
    float dx = tx - g.x;
    float dz = tz - g.z;
    float dist = sqrtf(dx * dx + dz * dz);
    float step = speed * delta;
    if (dist <= step || dist < 0.001f) {
        g.x = tx;
        g.z = tz;
        return true;
    }
    g.x += dx / dist * step;
    g.z += dz / dist * step;
    // Face the dominant travel axis
    if (fabsf(dx) > fabsf(dz)) g.faceDir = dx > 0.0f ? DIR_RIGHT : DIR_LEFT;
    else g.faceDir = dz > 0.0f ? DIR_DOWN : DIR_UP;
    return false;
}

void World::ghostTargetTile(const GhostInstance& g, const Player& player, int& tc, int& tr) const {
    if (g.state == GHOST_EATEN) {
        tc = DOOR_COL_I;
        tr = 11;
        return;
    }
    int pc, pr;
    tileOf(player.x, player.z, pc, pr);
    if (scatterMode) {
        static const int cornerC[4] = {26, 1, 27, 0};
        static const int cornerR[4] = {0, 0, 30, 30};
        tc = cornerC[g.id & 3];
        tr = cornerR[g.id & 3];
        return;
    }
    int fdir = player.facingDir != DIR_NONE ? player.facingDir : player.dir;
    int fdx = dirDx(fdir), fdz = dirDz(fdir);
    switch (g.id) {
        case 0: // Blinky: direct chase
            tc = pc; tr = pr;
            break;
        case 1: // Pinky: 4 tiles ahead of the player
            tc = pc + fdx * 4; tr = pr + fdz * 4;
            break;
        case 2: { // Inky: pivot 2 ahead of player, mirrored through Blinky
            int pivC = pc + fdx * 2, pivR = pr + fdz * 2;
            const GhostInstance& b = ghosts[0];
            tc = 2 * pivC - b.tileCol;
            tr = 2 * pivR - b.tileRow;
            break;
        }
        default: { // Clyde: chase until close, then shy away to his corner
            int dc = g.tileCol - pc, dr = g.tileRow - pr;
            if (dc * dc + dr * dr > 64) { tc = pc; tr = pr; }
            else { tc = 0; tr = 30; }
            break;
        }
    }
}

void World::decideGhostDir(GhostInstance& g, const Player& player) {
    if (g.dir == DIR_NONE) { g.dir = DIR_LEFT; g.faceDir = DIR_LEFT; return; }
    if (g.forceReverse) {
        g.dir = dirReverse(g.dir);
        g.faceDir = g.dir;
        g.forceReverse = false;
        return;
    }
    static const int order[4] = {DIR_UP, DIR_LEFT, DIR_DOWN, DIR_RIGHT};
    int rev = dirReverse(g.dir);
    int cands[4];
    int n = 0;
    for (int d : order) {
        if (d == rev) continue;
        int nc = g.tileCol + dirDx(d);
        int nr = g.tileRow + dirDz(d);
        if (isOpenForGhost(nc, nr)) cands[n++] = d;
    }
    if (n == 0) {
        g.dir = rev;
        g.faceDir = rev;
        return;
    }
    bool frightened = (g.state == GHOST_NORMAL && player.frightenedTimer > 0.0f);
    if (frightened) {
        g.dir = cands[randInt(n)];
    } else {
        int tc, tr;
        ghostTargetTile(g, player, tc, tr);
        int best = INT_MAX;
        int chosen = cands[0];
        for (int i = 0; i < n; i++) {
            int nc = g.tileCol + dirDx(cands[i]);
            int nr = g.tileRow + dirDz(cands[i]);
            if (nr == TUNNEL_ROW_I) nc = wrapCol(nc);
            int dc = nc - tc, dr = nr - tr;
            int dist2 = dc * dc + dr * dr;
            if (dist2 < best) { best = dist2; chosen = cands[i]; }
        }
        g.dir = chosen;
    }
    g.faceDir = g.dir;
}

void World::updateGhosts(float delta, const Player& player) {
    const float doorZ = 12.5f * MAZE_CELL_SIZE;
    const float aboveDoorZ = 11.5f * MAZE_CELL_SIZE;
    for (auto& g : ghosts) {
        if (!g.active) continue;
        switch (g.state) {
            case GHOST_IN_PEN:
                g.bobPhase += delta;
                g.x = g.baseX;
                g.z = g.baseZ + sinf(g.bobPhase * 4.0f) * 0.4f;
                g.faceDir = DIR_UP;
                g.releaseTimer -= delta;
                if (g.releaseTimer <= 0.0f) {
                    g.state = GHOST_EXITING;
                    g.exitStage = 0;
                }
                break;

            case GHOST_EXITING:
                if (g.exitStage == 0) {
                    if (moveTowards(g, HOUSE_CENTRE_X, doorZ, 7.0f, delta)) g.exitStage = 1;
                } else {
                    if (moveTowards(g, HOUSE_CENTRE_X, aboveDoorZ, 7.0f, delta)) {
                        g.state = GHOST_NORMAL;
                        g.tileCol = 13;
                        g.tileRow = 11;
                        g.dir = (g.id % 2 == 0) ? DIR_RIGHT : DIR_LEFT;
                        g.faceDir = g.dir;
                        g.distAlong = (g.dir == DIR_RIGHT) ? 1.5f : -1.5f;
                        g.forceReverse = false;
                    }
                }
                break;

            case GHOST_ENTERING:
                if (g.exitStage == 0) {
                    if (moveTowards(g, HOUSE_CENTRE_X, doorZ, 16.0f, delta)) g.exitStage = 1;
                } else {
                    if (moveTowards(g, g.baseX, g.baseZ, 10.0f, delta)) {
                        g.state = GHOST_IN_PEN;
                        g.releaseTimer = 0.8f;
                        g.bobPhase = 0.0f;
                    }
                }
                break;

            case GHOST_NORMAL:
            case GHOST_FRIGHTENED:
            case GHOST_EATEN: {
                float sp = ghostSpeedBase();
                if (g.state == GHOST_EATEN) {
                    sp = 17.0f;
                } else if (player.frightenedTimer > 0.0f) {
                    sp *= 0.55f;
                } else if (g.tileRow == TUNNEL_ROW_I) {
                    sp *= 0.55f;
                }
                g.distAlong += sp * delta;
                while (g.distAlong >= MAZE_CELL_SIZE) {
                    g.distAlong -= MAZE_CELL_SIZE;
                    int nc = g.tileCol + dirDx(g.dir);
                    int nr = g.tileRow + dirDz(g.dir);
                    if (nr == TUNNEL_ROW_I) nc = wrapCol(nc);
                    g.tileCol = nc;
                    g.tileRow = nr;
                    if (g.state == GHOST_EATEN && g.tileRow == 11 && g.tileCol == DOOR_COL_I) {
                        g.state = GHOST_ENTERING;
                        g.exitStage = 0;
                        g.x = (DOOR_COL_I + 0.5f) * MAZE_CELL_SIZE;
                        g.z = aboveDoorZ;
                        g.distAlong = 0.0f;
                        break;
                    }
                    decideGhostDir(g, player);
                }
                if (g.state == GHOST_NORMAL || g.state == GHOST_FRIGHTENED || g.state == GHOST_EATEN) {
                    float cx = ((float)g.tileCol + 0.5f) * MAZE_CELL_SIZE;
                    float cz = ((float)g.tileRow + 0.5f) * MAZE_CELL_SIZE;
                    g.x = cx + (float)dirDx(g.dir) * g.distAlong;
                    g.z = cz + (float)dirDz(g.dir) * g.distAlong;
                    if (g.tileRow == TUNNEL_ROW_I) {
                        if (g.x < 0.0f) g.x += WORLD_W_F;
                        else if (g.x >= WORLD_W_F) g.x -= WORLD_W_F;
                    }
                    g.faceDir = g.dir;
                    g.inTunnel = (g.tileRow == TUNNEL_ROW_I);
                }
                break;
            }
        }
    }
}

void World::updateVisibleScreens() {
    // Maze is fully resident in memory; kept for API compatibility with main loop.
}
