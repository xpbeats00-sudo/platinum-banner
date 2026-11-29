// Platinum Banner - health, weapons and hitscan (original implementation).
//
// Weapon definitions are data (see data/defs.ini). The bundled definitions are
// generic placeholders made for testing the framework; they do not describe
// any weapon from any game.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "pb/config.h"
#include "pb/math.h"

namespace pb::game {

struct Health {
    float current = 100;
    float max = 100;
    bool alive() const { return current > 0.0f; }
    // Returns the damage actually applied (never more than what was left).
    float apply(float damage);
    void heal(float amount);
};

struct WeaponDef {
    std::string id;
    std::string name;
    float damage = 10;           // per pellet
    float roundsPerMinute = 600;
    int magazine = 30;
    int reserveMax = 180;
    float reloadSeconds = 2.0f;
    float range = 80;            // metres
    float spreadDegrees = 0.5f;  // cone half-angle
    int pellets = 1;
    bool automatic = true;
};

// Reads every [weapon.<id>] section. Missing keys keep WeaponDef defaults.
std::vector<WeaponDef> loadWeaponDefs(const Config& config);

class Weapon {
public:
    explicit Weapon(WeaponDef def);
    const WeaponDef& def() const { return def_; }
    int magazine() const { return mag_; }
    int reserve() const { return reserve_; }
    bool reloading() const { return reloadRemaining_ > 0.0f; }
    float reloadRemaining() const { return reloadRemaining_; }

    void setAmmo(int magazine, int reserve);
    void update(float dt);
    // Returns the number of pellets fired this step (0 or def.pellets).
    // Semi-automatic weapons fire only on a new trigger press. Trying to fire
    // an empty magazine starts a reload.
    int tryFire(bool triggerHeld, bool triggerPressed);
    bool startReload();
    // Interrupts a reload without loading (used when switching weapons).
    void cancelReload() { reloadRemaining_ = 0.0f; }

private:
    WeaponDef def_;
    int mag_;
    int reserve_;
    float cooldown_ = 0.0f;
    float reloadRemaining_ = 0.0f;
};

class Loadout {
public:
    void add(Weapon w) { slots_.push_back(std::move(w)); }
    bool empty() const { return slots_.empty(); }
    std::size_t size() const { return slots_.size(); }
    int activeIndex() const { return active_; }
    Weapon& active() { return slots_[static_cast<std::size_t>(active_)]; }
    const Weapon& active() const { return slots_[static_cast<std::size_t>(active_)]; }
    Weapon& at(std::size_t i) { return slots_[i]; }
    const Weapon& at(std::size_t i) const { return slots_[i]; }
    // Returns false for an invalid slot or the already-active one.
    bool select(int index);
    void next();
    void update(float dt);

private:
    std::vector<Weapon> slots_;
    int active_ = 0;
};

// Small deterministic generator for spread (reproducible tests and replays).
class Rng {
public:
    explicit Rng(std::uint64_t seed = 0x9E3779B97F4A7C15ull) : state_(seed ? seed : 1) {}
    std::uint64_t next();
    float uniform();  // [0, 1)
private:
    std::uint64_t state_;
};

// Direction inside a cone of `halfAngleRadians` around `dir` (normalised).
Vec3 spreadDirection(Vec3 dir, float halfAngleRadians, Rng& rng);

}  // namespace pb::game
