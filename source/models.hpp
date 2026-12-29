#pragma once
#include "voxel_mesh.hpp"

struct ModelLibrary {
    // Primitives
    VboMesh unitBox;
    VboMesh unitPlane;
    VboMesh unitCone;

    // Maze (wall is a single voxel cube scaled per-cell by the renderer;
    // a light top cap is drawn with unitBox)
    VboMesh mazeWall;

    // Pellets
    VboMesh pelletSmall;
    VboMesh pelletPower;

    // Characters (origin: centre XZ, bottom Y = 0)
    VboMesh pacMan;
    VboMesh fruit;

    // Ghosts (eyes on the -Z face; rotate mesh Y to face travel direction)
    VboMesh ghostBlinky;
    VboMesh ghostPinky;
    VboMesh ghostInky;
    VboMesh ghostClyde;

    uint32_t totalVertices = 0;

    bool init();
    void destroy();
};
