#pragma once
#include <cstdint>
#include "types.hpp"

struct World;

struct Player {
    // Continuous world position (metres, maze origin at col0/row0 corner)
    float x = 0.0f;
    float z = 0.0f;

    // Camera
    float yaw = 1.5707963f;    // current (mirrors camYaw)
    float camYaw = 1.5707963f; // smoothed heading, 0 faces -Z
    float fov = BASE_FOV;
    float bobPhase = 0.0f;
    float bobY = 0.0f;

    // Cardinal movement state
    int dir = DIR_LEFT;       // current move direction (DIR_NONE when stopped at a wall)
    int wantDir = DIR_LEFT;   // buffered steering direction
    int facingDir = DIR_LEFT; // direction the camera faces
    bool moving = false;
    float animTime = 0.0f;    // mouth chomp phase driver
    // Last tile-centre decision (prevents missed/repeated turn decisions
    // when a frame ends exactly on a tile centre)
    int lastDecideCol = -999;
    int lastDecideRow = -999;
    int lastDecideDir = -1;
    // Previous-frame relative steering holds (edge detection for turns)
    bool prevRelFwd = false;
    bool prevRelBack = false;
    bool prevRelLeft = false;
    bool prevRelRight = false;

    // Game state
    int32_t score = 0;
    int32_t lives = 3;
    float frightenedTimer = 0.0f;
    int ghostChain = 0; // 0..3 -> 200,400,800,1600
    int lastEatPoints = 0;
    float lastEatTimer = 0.0f;
    bool extraLifeGiven = false;
    bool wakaAlt = false;
    bool isDead = false;
    bool isGameOver = false;
    bool newRecord = false;

    void reset();
    void update(float delta, const InputState& in, World& world, Settings& settings);
    float deathFadeFactor() const;
};
