// Platinum Banner - input actions and configurable bindings.
//
// Gameplay reads actions, never raw devices. Each action can be bound to any
// number of keyboard keys, mouse buttons and gamepad buttons/triggers; the
// bindings load from and save to the [bindings] section of a Config.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "pb/config.h"
#include "pb/input.h"

namespace pb {

enum class Action : std::uint8_t {
    MoveForward, MoveBack, MoveLeft, MoveRight,
    Jump, Sprint, Crouch,
    Fire, Aim, Reload, Interact,
    Weapon1, Weapon2, Weapon3, NextWeapon,
    ToggleCamera, Pause, ToggleFullscreen, QuickSave, QuickLoad,
    Count
};

std::string_view actionName(Action a);

struct InputBinding {
    enum class Device : std::uint8_t { Key, Mouse, PadButton, PadLeftTrigger, PadRightTrigger };
    Device device = Device::Key;
    std::uint16_t code = 0;  // Key / MouseButton value, or PadButton bit

    static InputBinding key(Key k) { return {Device::Key, static_cast<std::uint16_t>(k)}; }
    static InputBinding mouse(MouseButton b) { return {Device::Mouse, static_cast<std::uint16_t>(b)}; }
    static InputBinding pad(PadButton b) { return {Device::PadButton, static_cast<std::uint16_t>(b)}; }
    static InputBinding leftTrigger() { return {Device::PadLeftTrigger, 0}; }
    static InputBinding rightTrigger() { return {Device::PadRightTrigger, 0}; }

    std::string name() const;
    static bool fromName(std::string_view name, InputBinding& out);
    bool operator==(const InputBinding&) const = default;
};

class Bindings {
public:
    static constexpr std::size_t kCount = static_cast<std::size_t>(Action::Count);

    static Bindings defaults();
    // Overrides actions present in config ("bindings.jump = Space, PadA").
    // Unknown action or input names are skipped and listed in `warnings`.
    void load(const Config& config, std::vector<std::string>* warnings = nullptr);
    void store(Config& config) const;

    const std::vector<InputBinding>& get(Action a) const { return map_[static_cast<std::size_t>(a)]; }
    void set(Action a, std::vector<InputBinding> inputs) { map_[static_cast<std::size_t>(a)] = std::move(inputs); }

private:
    std::array<std::vector<InputBinding>, kCount> map_;
};

// Per-frame action view of an InputState.
struct ActionState {
    std::array<bool, Bindings::kCount> down{};
    std::array<bool, Bindings::kCount> pressed{};
    float moveX = 0;  // strafe, [-1, 1], +right
    float moveY = 0;  // forward, [-1, 1], +forward
    float lookX = 0;  // radians this frame, +right
    float lookY = 0;  // radians this frame, +up
    float weaponScroll = 0;

    bool isDown(Action a) const { return down[static_cast<std::size_t>(a)]; }
    bool wasPressed(Action a) const { return pressed[static_cast<std::size_t>(a)]; }
};

struct LookSettings {
    float mouseSensitivity = 0.0022f;  // radians per raw mouse count
    float padLookSpeed = 2.8f;         // radians/s at full deflection
    bool invertY = false;
};

ActionState evaluateActions(const InputState& in, const Bindings& b, float dt,
                            const LookSettings& look = {});

}  // namespace pb
