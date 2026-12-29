#include "player.hpp"
#include "world.hpp"
#include "audio.hpp"
#include <cmath>

extern AudioSystem g_audio;

struct RelHeld { bool fwd, back, left, right; };

static RelHeld relHeldFromInput(const InputState& in) {
    RelHeld r{in.wantUp, in.wantDown, in.wantLeft, in.wantRight};
    float ax = in.circleX, ay = in.circleY;
    if (fabsf(ax) > 0.45f && fabsf(ax) >= fabsf(ay)) {
        if (ax > 0.0f) r.right = true; else r.left = true;
    } else if (fabsf(ay) > 0.45f) {
        if (ay > 0.0f) r.fwd = true; else r.back = true;
    }
    return r;
}

void Player::reset() {
    score = 0;
    lives = 3;
    frightenedTimer = 0.0f;
    ghostChain = 0;
    lastEatPoints = 0;
    lastEatTimer = 0.0f;
    extraLifeGiven = false;
    wakaAlt = false;
    isDead = false;
    isGameOver = false;
    newRecord = false;
    dir = DIR_LEFT;
    wantDir = DIR_LEFT;
    facingDir = DIR_LEFT;
    yaw = yawForDir(DIR_LEFT);
    camYaw = yaw;
    moving = false;
    animTime = 0.0f;
    bobPhase = 0.0f;
    bobY = 0.0f;
    lastDecideCol = -999;
    lastDecideRow = -999;
    lastDecideDir = -1;
    prevRelFwd = false;
    prevRelBack = false;
    prevRelLeft = false;
    prevRelRight = false;
}

float Player::deathFadeFactor() const {
    return isDead ? 0.75f : 1.0f;
}

void Player::update(float delta, const InputState& in, World& world, Settings& settings) {
    (void)settings;
    if (isGameOver || isDead) return;
    if (world.phase != PHASE_PLAYING) { g_audio.setFrightenedMusic(false, 1.0f); return; }
    if (world.freezeTimer > 0.0f) return;

    if (frightenedTimer > 0.0f) {
        frightenedTimer -= delta;
        if (frightenedTimer < 0.0f) frightenedTimer = 0.0f;
    }
    // Frightened music: loop while powered; pitch rises as the power-up
    // runs out (<2s: faster, <0.7s: urgent) so danger is audible.
    if (frightenedTimer > 0.0f) {
        float rate = frightenedTimer < 0.7f ? 1.45f : (frightenedTimer < 2.0f ? 1.22f : 1.0f);
        g_audio.setFrightenedMusic(true, rate);
    } else {
        g_audio.setFrightenedMusic(false, 1.0f);
    }
    if (lastEatTimer > 0.0f) lastEatTimer -= delta;

    // Camera-relative steering (edge-triggered turns):
    // Up = keep facing (forward), Down = turn around, Left/Right = turn 90 degrees
    // relative to the current facing direction. Holding a direction does not
    // repeat the turn; releasing and pressing again turns once more.
    {
        RelHeld rel = relHeldFromInput(in);
        int refDir = (facingDir != DIR_NONE) ? facingDir : dir;
        bool leftEdge  = rel.left  && !prevRelLeft;
        bool rightEdge = rel.right && !prevRelRight;
        bool backEdge  = rel.back  && !prevRelBack;
        bool fwdEdge   = rel.fwd   && !prevRelFwd;
        if (leftEdge)       wantDir = dirLeftOf(refDir);
        else if (rightEdge) wantDir = dirRightOf(refDir);
        else if (backEdge)  wantDir = dirReverse(refDir);
        else if (fwdEdge)   wantDir = refDir;
        prevRelFwd = rel.fwd;
        prevRelBack = rel.back;
        prevRelLeft = rel.left;
        prevRelRight = rel.right;
    }

    // Instant reverse (classic Pac-Man)
    if (dir != DIR_NONE && wantDir == dirReverse(dir)) {
        dir = wantDir;
        facingDir = dir;
    }

    // Start moving again if stopped at a wall centre facing an open direction
    if (dir == DIR_NONE) {
        int tc, tr;
        world.tileOf(x, z, tc, tr);
        if (world.isOpenForPlayer(tc + dirDx(wantDir), tr + dirDz(wantDir))) {
            dir = wantDir;
            facingDir = dir;
        }
    }

    float speed = world.playerSpeed();
    if (frightenedTimer > 0.0f) speed *= 1.08f;

    float remaining = speed * delta;
    float movedDist = 0.0f;
    int guard = 0;
    while (remaining > 0.0001f && dir != DIR_NONE && guard++ < 64) {
        int tc, tr;
        world.tileOf(x, z, tc, tr);
        float cx = ((float)tc + 0.5f) * MAZE_CELL_SIZE;
        float cz = ((float)tr + 0.5f) * MAZE_CELL_SIZE;
        float vx = (float)dirDx(dir);
        float vz = (float)dirDz(dir);
        float off = (x - cx) * vx + (z - cz) * vz; // -CELL/2 .. +CELL/2 along dir

        bool alreadyDecided = (tc == lastDecideCol && tr == lastDecideRow && dir == lastDecideDir);
        if (!alreadyDecided && off + remaining >= 0.0f) {
            // Reach/pass this tile centre: snap to centre, decide direction.
            // The alreadyDecided guard also recovers decisions missed when a
            // previous frame ended exactly on the centre (off >= 0 here).
            float toCentre = -off;
            x += vx * toCentre;
            z += vz * toCentre;
            if (vx != 0.0f) z = cz; else x = cx;
            if (toCentre > 0.0f) {
                remaining -= toCentre;
                movedDist += toCentre;
            }

            int nd = DIR_NONE;
            if (wantDir != DIR_NONE && wantDir != dir &&
                world.isOpenForPlayer(tc + dirDx(wantDir), tr + dirDz(wantDir))) {
                nd = wantDir;
            } else if (world.isOpenForPlayer(tc + (int)vx, tr + (int)vz)) {
                nd = dir;
            } else if (wantDir != DIR_NONE &&
                       world.isOpenForPlayer(tc + dirDx(wantDir), tr + dirDz(wantDir))) {
                nd = wantDir;
            }
            lastDecideCol = tc;
            lastDecideRow = tr;
            lastDecideDir = (nd == DIR_NONE) ? dir : nd;
            if (nd == DIR_NONE) {
                dir = DIR_NONE;
                break;
            }
            dir = nd;
            facingDir = nd;
            continue;
        }

        float step = remaining < 0.08f ? remaining : 0.08f;
        x += vx * step;
        z += vz * step;
        remaining -= step;
        movedDist += step;

        if (tr == TUNNEL_ROW_I) {
            if (x < 0.0f) x += WORLD_W_F;
            else if (x >= WORLD_W_F) x -= WORLD_W_F;
        }
    }

    moving = (movedDist > 0.001f);
    if (moving) {
        animTime += delta * 11.0f;
        bobPhase += delta * 9.0f;
        bobY = sinf(bobPhase) * 0.05f;
    } else {
        bobY = lerpf(bobY, 0.0f, minf(1.0f, delta * 8.0f));
    }

    // Smooth camera yaw toward facing direction
    float targetYaw = yawForDir(facingDir);
    camYaw = angleLerp(camYaw, targetYaw, minf(1.0f, delta * 14.0f));
    if (fabsf(wrapAngle(targetYaw - camYaw)) < 0.001f) camYaw = targetYaw;
    yaw = camYaw;

    // Pellet collection
    PelletType pt;
    if (world.collectAt(x, z, pt)) {
        if (pt == PELLET_POWER) {
            score += 50;
            frightenedTimer = world.frightenedDurationForLevel();
            world.frightenedDuration = frightenedTimer;
            ghostChain = 0;
            world.reverseGhosts();
            g_audio.playPower();
        } else {
            score += 10;
            wakaAlt = !wakaAlt;
            g_audio.playWaka(wakaAlt);
        }
        if (!extraLifeGiven && score >= 10000) {
            extraLifeGiven = true;
            lives++;
            g_audio.playExtraLife();
        }
        if (world.pelletsRemaining <= 0) {
            world.startLevelClear();
            g_audio.playLevelClear();
            return;
        }
    }

    // Fruit collection
    if (world.fruitActive) {
        float dx = x - world.fruitX;
        float dz = z - world.fruitZ;
        if (dx * dx + dz * dz < 0.7f * MAZE_CELL_SIZE * 0.7f * MAZE_CELL_SIZE) {
            score += world.fruitPoints;
            world.lastFruitPoints = world.fruitPoints;
            world.fruitScoreTimer = 1.6f;
            world.fruitActive = false;
            g_audio.playFruit();
            if (!extraLifeGiven && score >= 10000) {
                extraLifeGiven = true;
                lives++;
                g_audio.playExtraLife();
            }
        }
    }

    // Ghost collision
    const float collideR2 = 1.7f * 1.7f;
    for (auto& g : world.ghosts) {
        if (!g.active) continue;
        if (g.state == GHOST_EATEN || g.state == GHOST_IN_PEN ||
            g.state == GHOST_ENTERING || g.state == GHOST_EXITING) continue;
        float dx = x - g.x;
        float dz = z - g.z;
        if (dx * dx + dz * dz > collideR2) continue;
        if (frightenedTimer > 0.0f) {
            static const int chainPts[4] = {200, 400, 800, 1600};
            int pts = chainPts[ghostChain & 3];
            if (ghostChain < 3) ghostChain++;
            score += pts;
            lastEatPoints = pts;
            lastEatTimer = 1.2f;
            g.state = GHOST_EATEN;
            g.forceReverse = false;
            world.freezeTimer = 0.45f;
            g_audio.playGhostEaten();
            if (!extraLifeGiven && score >= 10000) {
                extraLifeGiven = true;
                lives++;
                g_audio.playExtraLife();
            }
        } else {
            lives--;
            isDead = true;
            moving = false;
            g_audio.setFrightenedMusic(false, 1.0f);
            world.startDying();
            g_audio.playDeath();
        }
        break;
    }
}
