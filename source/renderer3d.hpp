#pragma once
#include <3ds.h>
#include <citro3d.h>
#include "types.hpp"
#include "models.hpp"
#include "gfx_backend.hpp"
#include "scene_renderer.hpp"

class World;
struct Player;

class Renderer3D {
public:
    bool init();
    void shutdown();

    void renderTopScreen(const World& world, const Player& player, float slider3D);

    C3D_RenderTarget* targetLeft()  const { return m_gfx.targetLeft(); }
    C3D_RenderTarget* targetRight() const { return m_gfx.targetRight(); }
    uint32_t totalMeshVertices()    const { return m_models.totalVertices; }
    const ModelLibrary& models()    const { return m_models; }

private:
    ModelLibrary m_models;
    GfxBackend   m_gfx;
    ChaseCamera  m_cam;
};
