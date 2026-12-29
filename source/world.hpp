#pragma once
#include <cstdint>
#include "types.hpp"
#include "map_data.hpp"

struct Player;

constexpr int TUNNEL_ROW_I = 14;
constexpr float WORLD_W_F = (float)MAZE_WIDTH * MAZE_CELL_SIZE;
constexpr float WORLD_H_F = (float)MAZE_HEIGHT * MAZE_CELL_SIZE;
// Spawn constants (player starts between cols 13/14 on row 19, facing west)
constexpr float SPAWN_X = 14.0f * MAZE_CELL_SIZE;
constexpr float SPAWN_Z = 19.5f * MAZE_CELL_SIZE;
// Fruit spot: row 23, col 12, drifts west along the row
constexpr float FRUIT_SPAWN_X = 12.5f * MAZE_CELL_SIZE;
constexpr float FRUIT_Z = 23.5f * MAZE_CELL_SIZE;
constexpr float HOUSE_CENTRE_X = 14.0f * MAZE_CELL_SIZE;
constexpr float HOUSE_CENTRE_Z = 14.5f * MAZE_CELL_SIZE;
constexpr int DOOR_ROW_I = 12;
constexpr int DOOR_COL_I = 13;

struct GhostInstance {
    bool active = false;
    int id = 0; // 0 Blinky, 1 Pinky, 2 Inky, 3 Clyde
    float x = 0.0f;
    float z = 0.0f;
    float baseX = 0.0f; // pen slot
    float baseZ = 0.0f;
    int tileCol = 0;
    int tileRow = 0;
    int dir = DIR_LEFT;
    int faceDir = DIR_LEFT;
    float distAlong = 0.0f; // metres past tile centre along dir (may start negative)
    GhostState state = GHOST_NORMAL;
    float releaseTimer = 0.0f;
    float bobPhase = 0.0f;
    int exitStage = 0;
    bool forceReverse = false;
    bool inTunnel = false;
};

class World {
public:
    int rack = 0;
    int level = 1;
    WorldPhase phase = PHASE_READY;
    float phaseTimer = 2.0f;
    float phaseElapsed = 0.0f;
    float time = 0.0f;
    float freezeTimer = 0.0f;

    uint8_t pelletTypeArr[MAZE_HEIGHT][MAZE_WIDTH];
    bool pelletAliveArr[MAZE_HEIGHT][MAZE_WIDTH];
    int pelletsRemaining = 0;
    int pelletsTotal = 0;
    int pelletsEatenLevel = 0;

    GhostInstance ghosts[4];

    // Fruit (moves west along row 20)
    bool fruitActive = false;
    float fruitX = 0.0f;
    float fruitZ = 0.0f;
    int fruitPoints = 100;
    float fruitScoreTimer = 0.0f;
    int lastFruitPoints = 0;
    bool fruitSpawned[2] = {false, false};

    // Chase/scatter wave + frightened duration (set by Player on power pellet)
    bool scatterMode = true;
    float modeTimer = 7.0f;
    int modeIndex = 0;
    float frightenedDuration = 6.5f;

    uint32_t rngState = 0x13579BDFu;

    void init();
    void fullReset();
    void loadRack(int rackIndex);
    void resetPositions(Player& player);
    void update(float delta, Player& player);
    void updateVisibleScreens();
    void startDying();
    void startLevelClear();
    void reverseGhosts();

    // Queries used by renderer / HUD / player
    char cellAt(int col, int row) const;
    bool isOpenForPlayer(int col, int row) const;
    bool isOpenForGhost(int col, int row) const;
    PelletType pelletAt(int col, int row) const;
    void tileOf(float x, float z, int& col, int& row) const;
    bool collectAt(float x, float z, PelletType& outType);

    float playerSpeed() const;
    float ghostSpeedBase() const;
    float frightenedDurationForLevel() const;
    static int fruitPointsForRack(int rackIndex);

private:
    float rand01();
    int randInt(int n);
    void advanceMode();
    void updateGhosts(float delta, const Player& player);
    void updatePenBob(float delta);
    bool moveTowards(GhostInstance& g, float tx, float tz, float speed, float delta);
    void decideGhostDir(GhostInstance& g, const Player& player);
    void ghostTargetTile(const GhostInstance& g, const Player& player, int& tc, int& tr) const;
    void spawnFruit();
};
