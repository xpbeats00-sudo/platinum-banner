// Platinum Banner - turns the game world into camera + draw items.
// Pure presentation: reads GameWorld, never changes it.
#pragma once

#include <vector>

#include "pb/camera.h"
#include "pb/renderer.h"
#include "pb/world.h"

namespace pb::app {

struct ViewResources {
    render::MeshHandle cube = render::kInvalidMesh;
    render::TextureHandle grid = render::kInvalidTexture;
    render::TextureHandle checker = render::kInvalidTexture;
};

// Creates the placeholder procedural textures and the cube mesh.
ViewResources createViewResources(render::Renderer& renderer);

struct ViewState {
    bool thirdPerson = false;
    float recoil = 0;        // decays toward 0; kicks the viewmodel back
    float damageFlash = 0;   // decays toward 0; tints the sky
};

// Camera for the current player view (first or third person). Third person
// pulls in when the boom would pass through geometry.
Camera makeCamera(const game::GameWorld& world, const ViewState& view, float fovYRadians);

void buildDrawList(const game::GameWorld& world, const ViewResources& res, const ViewState& view,
                   const Camera& camera, std::vector<render::DrawItem>& out);

}  // namespace pb::app
