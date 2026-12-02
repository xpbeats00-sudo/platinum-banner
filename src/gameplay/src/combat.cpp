#include "pb/combat.h"

#include <algorithm>
#include <cmath>

namespace pb::game {

float Health::apply(float damage) {
    if (damage <= 0.0f || !alive()) return 0.0f;
    const float applied = std::min(damage, current);
    current -= applied;
    return applied;
}

void Health::heal(float amount) {
    if (amount > 0.0f) current = std::min(max, current + amount);
}

std::vector<WeaponDef> loadWeaponDefs(const Config& c) {
    std::vector<WeaponDef> out;
    for (const auto& [key, value] : c.values()) {
        constexpr std::string_view prefix = "weapon.";
        if (key.rfind(prefix, 0) != 0) continue;
        const std::string rest = key.substr(prefix.size());
        const auto dot = rest.find('.');
        if (dot == std::string::npos || rest.substr(dot + 1) != "name") continue;
        const std::string id = rest.substr(0, dot);
        const std::string p = "weapon." + id + ".";
        WeaponDef d;
        d.id = id;
        d.name = value;
        d.damage = c.getFloat(p + "damage", d.damage);
        d.roundsPerMinute = c.getFloat(p + "rpm", d.roundsPerMinute);
        d.magazine = std::max(1, c.getInt(p + "magazine", d.magazine));
        d.reserveMax = std::max(0, c.getInt(p + "reserve", d.reserveMax));
        d.reloadSeconds = c.getFloat(p + "reload_seconds", d.reloadSeconds);
        d.range = c.getFloat(p + "range", d.range);
        d.spreadDegrees = c.getFloat(p + "spread_degrees", d.spreadDegrees);
        d.pellets = std::max(1, c.getInt(p + "pellets", d.pellets));
        d.automatic = c.getBool(p + "automatic", d.automatic);
        out.push_back(d);
    }
    return out;
}

Weapon::Weapon(WeaponDef def) : def_(std::move(def)), mag_(def_.magazine), reserve_(def_.reserveMax) {}

void Weapon::setAmmo(int magazine, int reserve) {
    mag_ = std::clamp(magazine, 0, def_.magazine);
    reserve_ = std::clamp(reserve, 0, def_.reserveMax);
    reloadRemaining_ = 0.0f;
}

void Weapon::update(float dt) {
    if (cooldown_ > 0.0f) cooldown_ = std::max(0.0f, cooldown_ - dt);
    if (reloadRemaining_ > 0.0f) {
        reloadRemaining_ -= dt;
        if (reloadRemaining_ <= 0.0f) {
            reloadRemaining_ = 0.0f;
            const int moved = std::min(def_.magazine - mag_, reserve_);
            mag_ += moved;
            reserve_ -= moved;
        }
    }
}

bool Weapon::startReload() {
    if (reloading() || mag_ >= def_.magazine || reserve_ <= 0) return false;
    reloadRemaining_ = def_.reloadSeconds;
    return true;
}

int Weapon::tryFire(bool held, bool pressed) {
    const bool trigger = def_.automatic ? held : pressed;
    if (!trigger || reloading() || cooldown_ > 0.0f) return 0;
    if (mag_ <= 0) {
        startReload();
        return 0;
    }
    --mag_;
    cooldown_ = 60.0f / std::max(1.0f, def_.roundsPerMinute);
    return def_.pellets;
}

bool Loadout::select(int index) {
    if (index < 0 || static_cast<std::size_t>(index) >= slots_.size() || index == active_) return false;
    active().cancelReload();
    active_ = index;
    return true;
}

void Loadout::next() {
    if (slots_.size() > 1) select((active_ + 1) % static_cast<int>(slots_.size()));
}

void Loadout::update(float dt) {
    // Only the held weapon progresses (cooldowns and reloads pause when stowed).
    if (!slots_.empty()) active().update(dt);
}

std::uint64_t Rng::next() {
    // xorshift64*
    state_ ^= state_ >> 12;
    state_ ^= state_ << 25;
    state_ ^= state_ >> 27;
    return state_ * 0x2545F4914F6CDD1Dull;
}

float Rng::uniform() { return static_cast<float>(next() >> 40) / static_cast<float>(1ull << 24); }

Vec3 spreadDirection(Vec3 dir, float halfAngle, Rng& rng) {
    if (halfAngle <= 0.0f) return dir;
    // Uniform over the spherical cap around +Z, then rotate onto `dir`.
    const float cosMax = std::cos(halfAngle);
    const float z = 1.0f - rng.uniform() * (1.0f - cosMax);
    const float r = std::sqrt(std::max(0.0f, 1.0f - z * z));
    const float phi = 2.0f * kPi * rng.uniform();
    const Vec3 local{r * std::cos(phi), r * std::sin(phi), z};
    const Vec3 helper = std::fabs(dir.z) < 0.9f ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    const Vec3 t = normalize(cross(helper, dir));
    const Vec3 b = cross(dir, t);
    return normalize(t * local.x + b * local.y + dir * local.z);
}

}  // namespace pb::game
