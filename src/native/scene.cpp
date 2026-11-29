#include "scene.h"

namespace pb {

TestScene::TestScene(render::MeshHandle cube) : cube_(cube) {}

void TestScene::step(float stepSeconds) {
    prevAngle_ = angle_;
    angle_ += stepSeconds * 0.9f;
}

void TestScene::buildDrawList(float alpha, std::vector<render::DrawItem>& out) const {
    out.clear();
    const float angle = prevAngle_ + (angle_ - prevAngle_) * alpha;

    // Ground slab: top surface at z = 0.
    out.push_back({cube_, Mat4::translation({0, 0, -0.25f}) * Mat4::scale({80, 80, 0.5f}),
                   {0.32f, 0.34f, 0.36f}});

    // Ring of pillars.
    constexpr int kPillars = 12;
    for (int i = 0; i < kPillars; ++i) {
        const float a = (2.0f * kPi * static_cast<float>(i)) / kPillars;
        const float h = 3.0f + 2.0f * static_cast<float>(i % 3);
        const Vec3 pos{std::cos(a) * 14.0f, std::sin(a) * 14.0f, h * 0.5f};
        out.push_back({cube_,
                       Mat4::translation(pos) * Mat4::rotationZ(a) * Mat4::scale({1.2f, 1.2f, h}),
                       {0.55f, 0.50f, 0.42f}});
    }

    // Spinning blocks in the middle.
    const Vec3 colors[3] = {{0.85f, 0.30f, 0.25f}, {0.25f, 0.65f, 0.85f}, {0.90f, 0.75f, 0.25f}};
    for (int i = 0; i < 3; ++i) {
        const float a = angle + static_cast<float>(i) * (2.0f * kPi / 3.0f);
        const Vec3 pos{std::cos(a) * 4.0f, std::sin(a) * 4.0f, 1.5f + 0.5f * std::sin(a * 2.0f)};
        out.push_back({cube_,
                       Mat4::translation(pos) * Mat4::rotationZ(a * 1.7f) *
                           Mat4::rotationX(a * 1.1f) * Mat4::scale({1.2f, 1.2f, 1.2f}),
                       colors[i]});
    }
    out.push_back({cube_, Mat4::translation({0, 0, 1.0f}) * Mat4::rotationZ(-angle * 0.5f) *
                              Mat4::scale({2, 2, 2}),
                   {0.80f, 0.80f, 0.85f}});
}

}  // namespace pb
