#pragma once
#include <cstdint>
#include <cmath>
#include <cstddef>

// Maze / world constants. CELL is world metres per maze tile.
constexpr float MAZE_CELL_SIZE = 3.0f;
// Low walls: Pac-Man and the ghosts tower over them, so approaching ghosts
// stay visible from afar. Corner cells get a small raised pillar instead.
constexpr float MAZE_WALL_HEIGHT = 1.15f;
constexpr float PLAYER_EYE_HEIGHT = 2.05f;
constexpr float BASE_FOV = 72.0f;
constexpr float TUNNEL_ROW_F = 14.0f;

constexpr int TOP_SCREEN_W = 400;
constexpr int TOP_SCREEN_H = 240;
constexpr int BOT_SCREEN_W = 320;
constexpr int BOT_SCREEN_H = 240;

enum GameState : uint8_t {
    STATE_MENU = 0,
    STATE_OPTIONS,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_GAMEOVER
};

enum WorldPhase : uint8_t {
    PHASE_READY = 0,
    PHASE_PLAYING,
    PHASE_DYING,
    PHASE_LEVEL_CLEAR
};

enum Lang : uint8_t {
    LANG_PT = 0,
    LANG_EN = 1
};

// Cardinal directions (classic Pac-Man steering)
enum Direction : uint8_t {
    DIR_NONE = 0,
    DIR_UP,    // north, -Z
    DIR_RIGHT, // east, +X
    DIR_DOWN,  // south, +Z
    DIR_LEFT   // west, -X
};

static inline int dirDx(int dir) {
    return dir == DIR_RIGHT ? 1 : (dir == DIR_LEFT ? -1 : 0);
}
static inline int dirDz(int dir) {
    return dir == DIR_DOWN ? 1 : (dir == DIR_UP ? -1 : 0);
}
static inline int dirReverse(int dir) {
    switch (dir) {
        case DIR_UP:    return DIR_DOWN;
        case DIR_DOWN:  return DIR_UP;
        case DIR_LEFT:  return DIR_RIGHT;
        case DIR_RIGHT: return DIR_LEFT;
        default:        return DIR_NONE;
    }
}
// Relative turns (camera/facing-relative steering)
static inline int dirLeftOf(int dir) {
    switch (dir) {
        case DIR_UP:    return DIR_LEFT;
        case DIR_LEFT:  return DIR_DOWN;
        case DIR_DOWN:  return DIR_RIGHT;
        case DIR_RIGHT: return DIR_UP;
        default:        return DIR_NONE;
    }
}
static inline int dirRightOf(int dir) {
    switch (dir) {
        case DIR_UP:    return DIR_RIGHT;
        case DIR_RIGHT: return DIR_DOWN;
        case DIR_DOWN:  return DIR_LEFT;
        case DIR_LEFT:  return DIR_UP;
        default:        return DIR_NONE;
    }
}
// Camera yaw (view RotY(-yaw)): yaw 0 faces -Z.
// forward = (-sin(yaw), -cos(yaw)) in XZ.
static inline float yawForDir(int dir) {
    switch (dir) {
        case DIR_UP:    return 0.0f;
        case DIR_RIGHT: return -1.5707963f;
        case DIR_DOWN:  return 3.14159265f;
        case DIR_LEFT:  return 1.5707963f;
        default:        return 0.0f;
    }
}

struct ColorRGBA {
    float r, g, b, a;
};

static inline ColorRGBA hexToRGBA(uint32_t hex, float a = 1.0f) {
    return {
        ((hex >> 16) & 0xFF) / 255.0f,
        ((hex >> 8)  & 0xFF) / 255.0f,
        (hex & 0xFF)         / 255.0f,
        a
    };
}

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }

static inline float wrapAngle(float a) {
    const float PI = 3.14159265f;
    while (a > PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}
static inline float angleLerp(float a, float b, float t) {
    return a + wrapAngle(b - a) * t;
}

struct Settings {
    Lang lang = LANG_EN;
    bool soundEnabled = true;
    bool minimapEnabled = true;
    uint32_t highScore = 0;
};

struct InputState {
    // Held cardinal steering (D-Pad held or Circle Pad dominant axis)
    bool wantUp = false;
    bool wantDown = false;
    bool wantLeft = false;
    bool wantRight = false;
    float circleX = 0.0f; // -1..1 (right positive)
    float circleY = 0.0f; // -1..1 (up positive)

    // Legacy / generic fields used by menus
    bool moveForward = false;
    bool moveBackward = false;
    bool actionPressed = false;
    bool actionJustPressed = false;
    bool backJustPressed = false;
    bool turnJustPressed = false;
    bool pauseJustPressed = false;
    bool muteJustPressed = false;
    bool minimapJustPressed = false;
    bool peekHeld = false;
    bool navUp = false;
    bool navDown = false;
    bool navLeft = false;
    bool navRight = false;
    bool touchDown = false;
    bool touchJustDown = false;
    int touchX = 0;
    int touchY = 0;
};

enum PelletType : uint8_t {
    PELLET_NONE = 0,
    PELLET_SMALL,
    PELLET_POWER
};

enum GhostState : uint8_t {
    GHOST_NORMAL = 0,    // roaming maze (may be frightened via player timer)
    GHOST_FRIGHTENED,    // set explicitly while frightened (kept for HUD/tests)
    GHOST_EATEN,         // eyes returning to the house door
    GHOST_IN_PEN,        // bobbing inside the ghost house
    GHOST_EXITING,       // scripted walk out of the door
    GHOST_ENTERING       // scripted walk back into the pen (eyes arrived)
};
