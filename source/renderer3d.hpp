#pragma once
#include <3ds.h>
#include <citro3d.h>
#include "types.hpp"
#include "voxel_mesh.hpp"
#include "models.hpp"

struct World;
struct Player;
struct GhostInstance;

class Renderer3D {
public:
    bool init();
    void shutdown();

    void renderTopScreen(const World& world, const Player& player, float slider3D);

    C3D_RenderTarget* targetLeft()  const { return m_targetLeft; }
    C3D_RenderTarget* targetRight() const { return m_targetRight; }
    uint32_t totalMeshVertices()    const { return m_models.totalVertices; }
    const ModelLibrary& models()    const { return m_models; }

private:
    void restore3DState();
    void bindMesh(const VboMesh& mesh);
    void drawMesh(const VboMesh& mesh, const C3D_Mtx& mv,
                  float tintR, float tintG, float tintB, float tintA,
                  bool unlit = false);

    void updateCamera(const Player& player);
    void renderEye(const World& world, const Player& player, float eyeIod, float fadeMult);
    void renderMaze(const World& world, const Player& player, const C3D_Mtx& view);
    void renderGhosts(const World& world, const Player& player, const C3D_Mtx& view);
    void renderGhostEyes(const World& world, const GhostInstance& g, const C3D_Mtx& view);
    void renderPacMan(const World& world, const Player& player, const C3D_Mtx& view);

    C3D_RenderTarget* m_targetLeft  = nullptr;
    C3D_RenderTarget* m_targetRight = nullptr;

    DVLB_s*         m_dvlb = nullptr;
    shaderProgram_s m_program;
    C3D_AttrInfo    m_attrInfo;
    C3D_BufInfo     m_bufInfo;

    int m_uLocProjection   = -1;
    int m_uLocModelView    = -1;
    int m_uLocLightVec     = -1;
    int m_uLocLightColor   = -1;
    int m_uLocAmbientColor = -1;
    int m_uLocTintColor    = -1;
    int m_uLocFogColor     = -1;
    int m_uLocFogParams    = -1;

    ModelLibrary m_models;
    const Vtx3D* m_boundVbo = nullptr;
    float m_fadeMult = 1.0f;

    // Smoothed third-person chase camera (shared by both eyes)
    float m_eyeX = 0.0f, m_eyeY = 0.0f, m_eyeZ = 0.0f;
    float m_camPitch = 0.343f;
    bool m_camInit = false;
};
