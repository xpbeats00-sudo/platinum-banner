#include "pb/input.h"

#include <algorithm>
#include <cmath>

namespace pb {

void InputState::setKey(Key k, bool isDownNow) {
    const auto i = static_cast<std::size_t>(k);
    if (i >= kKeyCount) return;
    if (isDownNow && !down[i]) pressed[i] = true;
    down[i] = isDownNow;
}

void InputState::setMouseButton(MouseButton b, bool isDownNow) {
    const auto i = static_cast<std::size_t>(b);
    if (i >= kMouseButtonCount) return;
    if (isDownNow && !mouseDown[i]) mousePressed[i] = true;
    mouseDown[i] = isDownNow;
}

void InputState::setPadButtons(std::uint16_t buttons) {
    pad.pressed = static_cast<std::uint16_t>(pad.pressed | (buttons & ~pad.buttons));
    pad.buttons = buttons;
}

void InputState::beginFrame() {
    pressed.fill(false);
    mousePressed.fill(false);
    pad.pressed = 0;
    mouseDeltaX = 0;
    mouseDeltaY = 0;
    wheel = 0;
}

void InputState::clearAll() {
    down.fill(false);
    pressed.fill(false);
    mouseDown.fill(false);
    mousePressed.fill(false);
    pad.pressed = 0;
    mouseDeltaX = 0;
    mouseDeltaY = 0;
    wheel = 0;
}

Stick applyRadialDeadzone(float x, float y, float deadzone) {
    const float mag = std::sqrt(x * x + y * y);
    if (mag <= deadzone || mag <= 0.0f) return {};
    const float clamped = std::min(mag, 1.0f);
    const float scaled = (clamped - deadzone) / (1.0f - deadzone);
    const float k = scaled / mag;
    return {x * k, y * k};
}

namespace {
constexpr std::string_view kKeyNames[] = {
    "W", "A", "S", "D", "Q", "E", "R", "F", "C", "G", "I", "M",
    "Digit1", "Digit2", "Digit3",
    "Space", "LeftCtrl", "LeftShift", "LeftAlt", "Escape", "Enter", "Tab",
    "Up", "Down", "Left", "Right",
    "F1", "F2", "F3", "F4", "F5", "F9", "F11",
};
static_assert(std::size(kKeyNames) == static_cast<std::size_t>(Key::Count));
}  // namespace

std::string_view keyName(Key k) {
    const auto i = static_cast<std::size_t>(k);
    return i < std::size(kKeyNames) ? kKeyNames[i] : std::string_view{};
}

std::optional<Key> keyFromName(std::string_view name) {
    for (std::size_t i = 0; i < std::size(kKeyNames); ++i) {
        if (kKeyNames[i] == name) return static_cast<Key>(i);
    }
    return std::nullopt;
}

}  // namespace pb
