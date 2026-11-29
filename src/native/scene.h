// Platinum Banner - placeholder test scene (original content, no game assets).
#pragma once

#include <vector>

#include "pb/renderer.h"

namespace pb {

// A ground slab, a ring of pillars and a few spinning blocks. `simTime` and
// `alpha` come from the fixed-step clock so motion is frame-rate independent.
class TestScene {
public:
    explicit TestScene(render::MeshHandle cube);

    void step(float stepSeconds);  // one fixed simulation step
    // Builds the draw list, interpolating between the previous and current
    // simulation state by alpha in [0, 1).
    void buildDrawList(float alpha, std::vector<render::DrawItem>& out) const;

private:
    render::MeshHandle cube_;
    float angle_ = 0.0f;
    float prevAngle_ = 0.0f;
};

}  // namespace pb
