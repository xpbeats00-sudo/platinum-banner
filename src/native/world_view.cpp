#include "world_view.h"

#include <algorithm>
#include <cmath>

#include "pb/procedural.h"

namespace pb::app {
namespace {

using render::DrawItem;

DrawItem boxItem(const ViewResources& r, const game::Aabb& b, Vec3 color, render::TextureHandle tex = render::kInvalidTexture,
                 float worldUv = 0) {
    DrawItem d;
    d.mesh = r.cube;
    d.model = Mat4::translation(b.center()) * Mat4::scale(b.max - b.min);
    d.color = color;
    d.texture = tex;
    d.worldUvScale = worldUv;
    return d;
}

DrawItem orientedBox(const ViewResources& r, Vec3 center, float yaw, float pitch, Vec3 size, Vec3 color) {
    DrawItem d;
    d.mesh = r.cube;
    d.model = Mat4::translation(center) * Mat4::rotationZ(yaw) * Mat4::rotationY(-pitch) * Mat4::scale(size);
    d.color = color;
    return d;
}

Vec3 enemyColor(game::AiState s) {
    switch (s) {
        case game::AiState::Idle: return {0.55f, 0.45f, 0.45f};
        case game::AiState::Search: return {0.80f, 0.65f, 0.25f};
        case game::AiState::Chase: return {0.90f, 0.50f, 0.20f};
        case game::AiState::Attack: return {0.90f, 0.22f, 0.18f};
        case game::AiState::Dead: return {0.2f, 0.2f, 0.2f};
    }
    return {1, 0, 1};
}

}  // namespace

ViewResources createViewResources(render::Renderer& renderer, const std::vector<Image>& destiny) {
    ViewResources r;
    r.cube = renderer.unitCube();
    // Placeholder procedural textures: 4 grid cells per texture, 8 checks.
    r.grid = renderer.createTexture(makeGrid(256, 4, 0xE8E8E8, 0x8A8A8A, 3));
    r.checker = renderer.createTexture(makeChecker(256, 8, 0xF0F0F0, 0xB8B8B8));
    for (const Image& img : destiny) r.destiny.push_back(renderer.createTexture(img));
    return r;
}

Camera makeCamera(const game::GameWorld& world, const ViewState& view, float fovY, Vec3 eye, float yaw, float pitch) {
    Camera cam;
    cam.fovY = fovY;
    cam.zNear = 0.05f;
    cam.zFar = 2000.0f;
    cam.yaw = yaw;
    cam.pitch = pitch;
    if (!view.thirdPerson) {
        cam.position = eye;
        return cam;
    }
    // Over-the-shoulder boom.
    const Vec3 fwd = cam.forward();
    const Vec3 pivot = eye + cam.right() * 0.55f + Vec3{0, 0, 0.25f};
    const Vec3 back = -fwd;
    float dist = 3.6f;
    if (const auto hit = world.staticWorld().raycast(pivot, back, dist + 0.3f)) dist = std::max(0.3f, hit->distance - 0.3f);
    cam.position = pivot + back * dist;
    return cam;
}

void buildDrawList(const game::GameWorld& world, const ViewResources& r, const ViewState& view, const Camera& cam,
                   std::vector<DrawItem>& out) {
    out.clear();

    // Level geometry.
    std::size_t textured = 0;
    for (const game::LevelBox& b : world.level().boxes) {
        render::TextureHandle tex = render::kInvalidTexture;
        if (b.material == game::Material::Grid) tex = r.grid;
        else if (b.material == game::Material::Checker) tex = r.checker;
        Vec3 color = b.color;
        if (tex != render::kInvalidTexture && !r.destiny.empty()) {
            // Real textures in place of the placeholder patterns, shown at their own colours.
            tex = r.destiny[textured++ % r.destiny.size()];
            color = {1, 1, 1};
        }
        out.push_back(boxItem(r, b.box, color, tex, tex == render::kInvalidTexture ? 0.0f : 0.25f));
    }

    // Objective marker: a pad on the area's floor and a tall beam.
    if (const game::ObjectiveDef* o = world.mission().currentObjective()) {
        if (o->type != game::ObjectiveType::DefeatEnemies) {
            const game::Aabb a = o->area;
            const Vec3 c = a.center();
            const float pulse = 0.75f + 0.25f * std::sin(static_cast<float>(world.time()) * 4.0f);
            const Vec3 col = o->type == game::ObjectiveType::Interact ? Vec3{0.3f, 0.9f, 0.5f} : Vec3{0.25f, 0.75f, 1.0f};
            out.push_back(boxItem(r, {{a.min.x, a.min.y, a.min.z}, {a.max.x, a.max.y, a.min.z + 0.04f}}, col * pulse));
            out.push_back(boxItem(r, game::Aabb::fromCenter({c.x, c.y, a.min.z + 6.0f}, {0.08f, 0.08f, 6.0f}), col));
        }
    }

    // Enemies: body plus a visor showing where they face.
    for (const game::Enemy& e : world.enemies()) {
        if (!e.health.alive()) continue;
        const Vec3 shift = lerp(e.previousPosition, e.position, view.alpha) - e.position;
        const game::Aabb b{e.bounds().min + shift, e.bounds().max + shift};
        const float hp = e.health.max > 0 ? e.health.current / e.health.max : 0;
        out.push_back(boxItem(r, b, enemyColor(e.state) * (0.55f + 0.45f * hp)));
        const Vec3 he = e.def.halfExtents;
        const Vec3 visor = e.eyePosition() + shift + Vec3{std::cos(e.yaw), std::sin(e.yaw), 0} * he.x;
        out.push_back(orientedBox(r, visor, e.yaw, 0, {0.12f, he.y * 1.4f, 0.12f}, {0.95f, 0.85f, 0.3f}));
    }

    const bool alive = world.playerHealth().alive();
    // Player body (third person only).
    if (view.thirdPerson && alive) {
        const game::Aabb body{world.player().bounds().min + view.playerShift,
                              world.player().bounds().max + view.playerShift};
        out.push_back(boxItem(r, body, {0.25f, 0.45f, 0.85f}));
        const Vec3 visor = world.player().eyePosition() + view.playerShift + Vec3{std::cos(world.yaw()), std::sin(world.yaw()), 0} * 0.36f;
        out.push_back(orientedBox(r, visor, world.yaw(), 0, {0.1f, 0.5f, 0.1f}, {0.8f, 0.9f, 1.0f}));
    }

    // Shot impacts.
    for (const game::Impact& i : world.impacts()) {
        const float s = 0.06f + 0.1f * (i.age / game::GameWorld::kImpactLifetime);
        out.push_back(boxItem(r, game::Aabb::fromCenter(i.position, {s, s, s}),
                              i.hitEnemy ? Vec3{1.0f, 0.85f, 0.2f} : Vec3{0.8f, 0.8f, 0.8f}));
    }

    if (!alive || world.loadout().empty()) return;
    const Vec3 fwd = cam.forward();
    const Vec3 right = cam.right();
    const Vec3 up = cross(right, fwd);

    // First-person viewmodel: a simple block per weapon slot (placeholder).
    if (!view.thirdPerson) {
        static const Vec3 kSlotColors[] = {{0.30f, 0.32f, 0.36f}, {0.45f, 0.34f, 0.24f}, {0.26f, 0.36f, 0.30f}};
        const int slot = world.loadout().activeIndex();
        const auto& w = world.loadout().active();
        float lower = 0.0f;
        if (w.reloading()) lower = 0.12f * std::sin(std::clamp(w.reloadRemaining() / w.def().reloadSeconds, 0.0f, 1.0f) * kPi);
        const Vec3 pos = cam.position + fwd * (0.55f - view.recoil * 0.05f) + right * 0.21f - up * (0.20f + lower);
        out.push_back(orientedBox(r, pos, cam.yaw, cam.pitch, {0.30f, 0.04f, 0.055f}, kSlotColors[slot % 3]));
    }

    // Crosshair dot.
    out.push_back(boxItem(r, game::Aabb::fromCenter(cam.position + fwd * 1.0f, {0.0035f, 0.0035f, 0.0035f}),
                          {1.0f, 1.0f, 1.0f}));
}

}  // namespace pb::app
