#include "models.hpp"
#include "types.hpp"
#include <3ds.h>
#include <cmath>

namespace {

constexpr uint32_t C_PELLET   = 0xffdf7a; // pale yellow dots
constexpr uint32_t C_PELLET_POWER = 0xffc81e; // vivid gold energizer
constexpr uint32_t C_PACMAN   = 0xffd800;
constexpr uint32_t C_PACMAN_HI= 0xfff066;
constexpr uint32_t C_BLACK    = 0x101010;
constexpr uint32_t C_BOW      = 0xff4060;
constexpr uint32_t C_BLINKY   = 0xff2020;
constexpr uint32_t C_PINKY    = 0xffb8de;
constexpr uint32_t C_INKY     = 0x00e5ff;
constexpr uint32_t C_CLYDE    = 0xff9020;
constexpr uint32_t C_EYE_W    = 0xffffff;
constexpr uint32_t C_EYE_B    = 0x2438ff;
constexpr uint32_t C_CHERRY   = 0xe81030;
constexpr uint32_t C_STEM     = 0x3a8a30;
constexpr uint32_t C_LEAF     = 0x38c838;

// One voxel cube, XZ-centred, base at Y=0. Renderer scales it per maze cell.
static VboMesh buildWallCube() {
    VoxelBuilder vb;
    vb.add(0, 0, 0, 0xf2a088); // peach-pink arcade wall
    return vb.build(1.0f, 2);
}

static VboMesh buildPelletSmall() {
    VoxelBuilder vb;
    vb.add(0, 0, 0, C_PELLET);
    return vb.build(0.34f, 1);
}

static VboMesh buildPelletPower() {
    VoxelBuilder vb;
    vb.add(0, 0, 0, C_PELLET_POWER);
    vb.add(0, 1, 0, C_PELLET_POWER);
    vb.add(1, 0, 0, C_PELLET_POWER);
    vb.add(-1, 0, 0, C_PELLET_POWER);
    vb.add(0, 0, 1, C_PELLET_POWER);
    vb.add(0, 0, -1, C_PELLET_POWER);
    return vb.build(0.44f, 1);
}

// Ms Pac-Man facing -Z: rounded voxel sphere (fine 11x11 grid, per-layer disc
// radius) with a mouth wedge cut into the front and a pink bow on top.
// Cubes are the pixels; the fine grid keeps the silhouette round.
static VboMesh buildPacMan() {
    VoxelBuilder vb;
    const float vs = 0.24f;
    const float R = 5.0f;
    static const float layerScale[7] = {0.76f, 0.93f, 1.0f, 1.0f, 0.93f, 0.76f, 0.48f};
    // Eyes first (builder keeps first voxel at a coordinate)
    vb.add(-2, 4, -4, C_BLACK);
    vb.add(2, 4, -4, C_BLACK);
    for (int y = 0; y <= 6; y++) {
        float rr = R * layerScale[y];
        float rr2 = rr * rr + 0.5f;
        for (int z = -5; z <= 5; z++) {
            for (int x = -5; x <= 5; x++) {
                float d2 = (float)(x * x + z * z);
                if (d2 > rr2) continue;
                // Mouth wedge: front (-Z) cone notch toward the centre
                if (z < 0 && x * x + z * z > 3 && fabsf((float)x) <= (float)(-z) * 0.62f) continue;
                uint32_t col = (y == 4 && x == 0 && z == 0) ? C_PACMAN_HI : C_PACMAN;
                vb.add(x, y, z, col);
            }
        }
    }
    // Ms Pac-Man bow on top: two pink loops + darker knot
    vb.add(-3, 7, 0, C_BOW);
    vb.add(-2, 7, 0, C_BOW);
    vb.add(-2, 7, -1, C_BOW);
    vb.add(1, 7, 0, C_BOW);
    vb.add(2, 7, 0, C_BOW);
    vb.add(3, 7, 0, C_BOW);
    vb.add(2, 7, -1, C_BOW);
    vb.add(0, 7, 0, 0xd81838);
    vb.add(0, 7, -1, 0xd81838);
    return vb.build(vs, 2);
}

static VboMesh buildGhost(uint32_t bodyCol) {
    VoxelBuilder vb;
    const float vs = 0.30f;
    // Eyes on the -Z face first: white 2 tall, blue pupil in the lower voxel
    vb.add(-1, 4, -2, C_EYE_W);
    vb.add(1, 4, -2, C_EYE_W);
    vb.add(-1, 3, -2, C_EYE_B);
    vb.add(1, 3, -2, C_EYE_B);
    // Body: rounded dome top, straight sides, wavy feet row
    for (int y = 0; y <= 5; y++) {
        for (int z = -1; z <= 1; z++) {
            for (int x = -2; x <= 2; x++) {
                if (y == 5 && (x == -2 || x == 2)) continue;       // dome corners
                if (y == 0 && (x == -1 || x == 1)) continue;       // wavy feet
                vb.add(x, y, z, bodyCol);
            }
        }
    }
    return vb.build(vs, 2);
}

static VboMesh buildFruit() {
    VoxelBuilder vb;
    const float vs = 0.26f;
    // Two cherries
    vb.addBox(-3, 0, -1, -2, 1, 0, C_CHERRY);
    vb.addBox(1, 0, -1, 2, 1, 0, C_CHERRY);
    vb.add(-3, 1, -2, 0xffffff);
    vb.add(1, 1, -2, 0xffffff);
    // Stems meeting at the top, plus a leaf
    vb.add(-2, 2, 0, C_STEM);
    vb.add(-1, 3, 0, C_STEM);
    vb.add(0, 4, 0, C_STEM);
    vb.add(1, 3, 0, C_STEM);
    vb.add(1, 2, 0, C_STEM);
    vb.add(1, 4, 0, C_LEAF);
    vb.add(2, 4, 0, C_LEAF);
    vb.add(2, 5, 0, C_LEAF);
    return vb.build(vs, 2);
}

static void addVerts(uint32_t& total, const VboMesh& m) { total += m.vertexCount; }

} // namespace

bool ModelLibrary::init() {
    totalVertices = 0;

    unitBox   = buildUnitBoxMesh();   addVerts(totalVertices, unitBox);
    unitPlane = buildUnitPlaneMesh(); addVerts(totalVertices, unitPlane);
    unitCone  = buildUnitConeMesh(8); addVerts(totalVertices, unitCone);

    mazeWall      = buildWallCube();    addVerts(totalVertices, mazeWall);
    pelletSmall   = buildPelletSmall(); addVerts(totalVertices, pelletSmall);
    pelletPower   = buildPelletPower(); addVerts(totalVertices, pelletPower);
    pacMan        = buildPacMan();      addVerts(totalVertices, pacMan);
    fruit         = buildFruit();       addVerts(totalVertices, fruit);

    ghostBlinky = buildGhost(C_BLINKY); addVerts(totalVertices, ghostBlinky);
    ghostPinky  = buildGhost(C_PINKY);  addVerts(totalVertices, ghostPinky);
    ghostInky   = buildGhost(C_INKY);   addVerts(totalVertices, ghostInky);
    ghostClyde  = buildGhost(C_CLYDE);  addVerts(totalVertices, ghostClyde);

    return unitBox.valid() && mazeWall.valid() && pacMan.valid() && ghostBlinky.valid();
}

void ModelLibrary::destroy() {
    unitBox.destroy();
    unitPlane.destroy();
    unitCone.destroy();
    mazeWall.destroy();
    pelletSmall.destroy();
    pelletPower.destroy();
    pacMan.destroy();
    fruit.destroy();
    ghostBlinky.destroy();
    ghostPinky.destroy();
    ghostInky.destroy();
    ghostClyde.destroy();
    totalVertices = 0;
}
