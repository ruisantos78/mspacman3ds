#pragma once

class GfxBackend;
class World;
struct Player;

// Smoothed third-person chase camera shared between 3DS (both stereo eyes) and Web.
struct ChaseCamera {
    float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f;
    float camPitch = 0.343f;
    bool init = false;

    void reset() { init = false; }
    void update(const Player& player, bool bobEnabled = true);
};

namespace SceneRenderer {

void renderView(GfxBackend& gfx, const ChaseCamera& cam,
                const World& world, const Player& player,
                float eyeIod, float fadeMult, float aspect);

} // namespace SceneRenderer
