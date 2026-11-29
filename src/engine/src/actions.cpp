#include "pb/actions.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace pb {
namespace {

constexpr std::string_view kActionNames[] = {
    "move_forward", "move_back", "move_left", "move_right",
    "jump", "sprint", "crouch",
    "fire", "aim", "reload", "interact",
    "weapon_1", "weapon_2", "weapon_3", "next_weapon",
    "toggle_camera", "pause", "toggle_fullscreen", "quick_save", "quick_load",
};
static_assert(std::size(kActionNames) == Bindings::kCount);

struct PadName {
    std::string_view name;
    PadButton bit;
};
constexpr PadName kPadNames[] = {
    {"PadA", PadA}, {"PadB", PadB}, {"PadX", PadX}, {"PadY", PadY},
    {"PadLB", PadLB}, {"PadRB", PadRB}, {"PadBack", PadBack}, {"PadStart", PadStart},
    {"PadLS", PadLS}, {"PadRS", PadRS},
    {"PadDUp", PadDUp}, {"PadDDown", PadDDown}, {"PadDLeft", PadDLeft}, {"PadDRight", PadDRight},
};
constexpr std::string_view kMouseNames[] = {"MouseLeft", "MouseRight", "MouseMiddle"};
constexpr float kTriggerThreshold = 0.35f;

std::string_view trim(std::string_view s) {
    const auto a = s.find_first_not_of(" \t");
    if (a == std::string_view::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t") - a + 1);
}

bool bindingDown(const InputState& in, const InputBinding& b) {
    switch (b.device) {
        case InputBinding::Device::Key: return in.isDown(static_cast<Key>(b.code));
        case InputBinding::Device::Mouse: return in.isDown(static_cast<MouseButton>(b.code));
        case InputBinding::Device::PadButton: return in.pad.connected && (in.pad.buttons & b.code) != 0;
        case InputBinding::Device::PadLeftTrigger: return in.pad.connected && in.pad.leftTrigger > kTriggerThreshold;
        case InputBinding::Device::PadRightTrigger: return in.pad.connected && in.pad.rightTrigger > kTriggerThreshold;
    }
    return false;
}

bool bindingPressed(const InputState& in, const InputBinding& b) {
    switch (b.device) {
        case InputBinding::Device::Key: return in.wasPressed(static_cast<Key>(b.code));
        case InputBinding::Device::Mouse: return in.wasPressed(static_cast<MouseButton>(b.code));
        case InputBinding::Device::PadButton: return in.pad.connected && (in.pad.pressed & b.code) != 0;
        // Triggers have no edge in the raw state; the caller derives one from
        // the previous frame's ActionState if it needs it.
        case InputBinding::Device::PadLeftTrigger:
        case InputBinding::Device::PadRightTrigger: return false;
    }
    return false;
}

}  // namespace

std::string_view actionName(Action a) {
    const auto i = static_cast<std::size_t>(a);
    return i < Bindings::kCount ? kActionNames[i] : std::string_view{};
}

std::string InputBinding::name() const {
    switch (device) {
        case Device::Key: return std::string(keyName(static_cast<Key>(code)));
        case Device::Mouse: return code < std::size(kMouseNames) ? std::string(kMouseNames[code]) : "?";
        case Device::PadButton:
            for (const auto& p : kPadNames) {
                if (p.bit == code) return std::string(p.name);
            }
            return "?";
        case Device::PadLeftTrigger: return "PadLT";
        case Device::PadRightTrigger: return "PadRT";
    }
    return "?";
}

bool InputBinding::fromName(std::string_view name, InputBinding& out) {
    if (const auto k = keyFromName(name)) {
        out = key(*k);
        return true;
    }
    for (std::size_t i = 0; i < std::size(kMouseNames); ++i) {
        if (kMouseNames[i] == name) {
            out = mouse(static_cast<MouseButton>(i));
            return true;
        }
    }
    for (const auto& p : kPadNames) {
        if (p.name == name) {
            out = pad(p.bit);
            return true;
        }
    }
    if (name == "PadLT") { out = leftTrigger(); return true; }
    if (name == "PadRT") { out = rightTrigger(); return true; }
    return false;
}

Bindings Bindings::defaults() {
    using B = InputBinding;
    Bindings b;
    b.set(Action::MoveForward, {B::key(Key::W), B::key(Key::Up)});
    b.set(Action::MoveBack, {B::key(Key::S), B::key(Key::Down)});
    b.set(Action::MoveLeft, {B::key(Key::A), B::key(Key::Left)});
    b.set(Action::MoveRight, {B::key(Key::D), B::key(Key::Right)});
    b.set(Action::Jump, {B::key(Key::Space), B::pad(PadA)});
    b.set(Action::Sprint, {B::key(Key::LeftShift), B::pad(PadLS)});
    b.set(Action::Crouch, {B::key(Key::LeftCtrl), B::key(Key::C), B::pad(PadB)});
    b.set(Action::Fire, {B::mouse(MouseButton::Left), B::rightTrigger()});
    b.set(Action::Aim, {B::mouse(MouseButton::Right), B::leftTrigger()});
    b.set(Action::Reload, {B::key(Key::R), B::pad(PadX)});
    b.set(Action::Interact, {B::key(Key::E), B::pad(PadX)});
    b.set(Action::Weapon1, {B::key(Key::Digit1)});
    b.set(Action::Weapon2, {B::key(Key::Digit2)});
    b.set(Action::Weapon3, {B::key(Key::Digit3)});
    b.set(Action::NextWeapon, {B::key(Key::Q), B::pad(PadY)});
    b.set(Action::ToggleCamera, {B::key(Key::F1), B::pad(PadRS)});
    b.set(Action::Pause, {B::key(Key::Escape), B::pad(PadStart)});
    b.set(Action::ToggleFullscreen, {B::key(Key::F11)});
    b.set(Action::QuickSave, {B::key(Key::F5)});
    b.set(Action::QuickLoad, {B::key(Key::F9)});
    return b;
}

void Bindings::load(const Config& config, std::vector<std::string>* warnings) {
    for (std::size_t i = 0; i < kCount; ++i) {
        const auto value = config.get(std::format("bindings.{}", kActionNames[i]));
        if (!value) continue;
        std::vector<InputBinding> inputs;
        std::string_view rest = *value;
        while (!rest.empty()) {
            const auto comma = rest.find(',');
            const std::string_view token = trim(rest.substr(0, comma));
            rest = comma == std::string_view::npos ? std::string_view{} : rest.substr(comma + 1);
            if (token.empty()) continue;
            InputBinding b;
            if (InputBinding::fromName(token, b)) inputs.push_back(b);
            else if (warnings) warnings->push_back(std::format("unknown input '{}' for {}", token, kActionNames[i]));
        }
        map_[i] = std::move(inputs);  // an empty list unbinds the action
    }
    if (warnings) {
        for (const auto& [key, v] : config.values()) {
            if (key.rfind("bindings.", 0) != 0) continue;
            const std::string_view action = std::string_view(key).substr(9);
            if (std::find(std::begin(kActionNames), std::end(kActionNames), action) == std::end(kActionNames)) {
                warnings->push_back(std::format("unknown action '{}'", action));
            }
        }
    }
}

void Bindings::store(Config& config) const {
    for (std::size_t i = 0; i < kCount; ++i) {
        std::string joined;
        for (const auto& b : map_[i]) {
            if (!joined.empty()) joined += ", ";
            joined += b.name();
        }
        config.set(std::format("bindings.{}", kActionNames[i]), joined);
    }
}

ActionState evaluateActions(const InputState& in, const Bindings& b, float dt, const LookSettings& look) {
    ActionState s;
    for (std::size_t i = 0; i < Bindings::kCount; ++i) {
        for (const InputBinding& ib : b.get(static_cast<Action>(i))) {
            s.down[i] = s.down[i] || bindingDown(in, ib);
            s.pressed[i] = s.pressed[i] || bindingPressed(in, ib);
        }
    }
    float mx = (s.isDown(Action::MoveRight) ? 1.0f : 0.0f) - (s.isDown(Action::MoveLeft) ? 1.0f : 0.0f);
    float my = (s.isDown(Action::MoveForward) ? 1.0f : 0.0f) - (s.isDown(Action::MoveBack) ? 1.0f : 0.0f);
    if (in.pad.connected) {
        mx += in.pad.leftX;
        my += in.pad.leftY;
    }
    const float mag = std::sqrt(mx * mx + my * my);
    if (mag > 1.0f) {
        mx /= mag;
        my /= mag;
    }
    s.moveX = mx;
    s.moveY = my;

    const float invert = look.invertY ? -1.0f : 1.0f;
    if (in.mouseCaptured) {
        s.lookX += in.mouseDeltaX * look.mouseSensitivity;
        s.lookY -= in.mouseDeltaY * look.mouseSensitivity * invert;
    }
    if (in.pad.connected) {
        s.lookX += in.pad.rightX * look.padLookSpeed * dt;
        s.lookY += in.pad.rightY * look.padLookSpeed * dt * invert;
    }
    s.weaponScroll = in.wheel;
    return s;
}

}  // namespace pb
