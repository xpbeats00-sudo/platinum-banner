// Platinum Banner - turns the game world into camera + draw items.
// Pure presentation: reads GameWorld, never changes it.
#pragma once

#include <vector>

#include "pb/camera.h"
#include "pb/procedural.h"
#include "pb/renderer.h"
#include "pb/world.h"

namespace pb::app {

struct ViewResources {
    render::MeshHandle cube = render::kInvalidMesh;
    render::TextureHandle grid = render::kInvalidTexture;
    render::TextureHandle checker = render::kInvalidTexture;
    // Real Destiny textures from the user's packages (optional); level surfaces cycle through them.
    std::vector<render::TextureHandle> destiny;
};

// Creates the placeholder procedural textures and the cube mesh, plus GPU textures for `destiny`.
ViewResources createViewResources(render::Renderer& renderer, const std::vector<Image>& destiny = {});

struct ViewState {
    bool thirdPerson = false;
    float recoil = 0;        // decays toward 0; kicks the viewmodel back
    float damageFlash = 0;   // decays toward 0; tints the sky
    // Render interpolation between the last two simulation steps.
    float alpha = 1.0f;      // 0 = previous step, 1 = current step
    Vec3 playerShift;        // interpolated eye minus current eye
};

// Camera for the current player view (first or third person). Third person
// pulls in when the boom would pass through geometry.
// `eye`, `yaw` and `pitch` are passed in so the caller can interpolate the
// position between simulation steps and apply mouse look at frame rate.
Camera makeCamera(const game::GameWorld& world, const ViewState& view, float fovYRadians, Vec3 eye, float yaw,
                  float pitch);

void buildDrawList(const game::GameWorld& world, const ViewResources& res, const ViewState& view,
                   const Camera& camera, std::vector<render::DrawItem>& out);

}  // namespace pb::app
