// Platinum Banner - device-independent input model.
// The platform layer fills InputState; gameplay code only reads it.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace pb {

enum class Key : std::uint8_t {
    W, A, S, D, Q, E, R, F,
    Space, LeftCtrl, LeftShift, Escape, Enter, Tab,
    Up, Down, Left, Right,
    F1, F2, F3, F4,
    Count
};

enum class MouseButton : std::uint8_t { Left, Right, Middle, Count };

// Bit flags matching the common Xbox layout.
enum PadButton : std::uint16_t {
    PadA = 1 << 0, PadB = 1 << 1, PadX = 1 << 2, PadY = 1 << 3,
    PadLB = 1 << 4, PadRB = 1 << 5, PadBack = 1 << 6, PadStart = 1 << 7,
    PadLS = 1 << 8, PadRS = 1 << 9,
    PadDUp = 1 << 10, PadDDown = 1 << 11, PadDLeft = 1 << 12, PadDRight = 1 << 13,
};

struct GamepadState {
    bool connected = false;
    // Sticks after deadzone, each axis in [-1, 1]; +Y is up/forward.
    float leftX = 0, leftY = 0, rightX = 0, rightY = 0;
    // Triggers in [0, 1].
    float leftTrigger = 0, rightTrigger = 0;
    std::uint16_t buttons = 0;
};

struct InputState {
    static constexpr std::size_t kKeyCount = static_cast<std::size_t>(Key::Count);
    static constexpr std::size_t kMouseButtonCount = static_cast<std::size_t>(MouseButton::Count);

    std::array<bool, kKeyCount> down{};     // currently held
    std::array<bool, kKeyCount> pressed{};  // went down this frame
    std::array<bool, kMouseButtonCount> mouseDown{};
    float mouseDeltaX = 0;  // raw counts this frame, +X right
    float mouseDeltaY = 0;  // raw counts this frame, +Y down
    float wheel = 0;        // notches this frame
    bool mouseCaptured = false;
    GamepadState pad;

    bool isDown(Key k) const { return down[static_cast<std::size_t>(k)]; }
    bool wasPressed(Key k) const { return pressed[static_cast<std::size_t>(k)]; }

    // Platform layer: record a key transition.
    void setKey(Key k, bool isDownNow);
    // Clears per-frame edges and deltas. Call once per frame before pumping.
    void beginFrame();
    // Releases everything (focus loss).
    void clearAll();
};

struct Stick {
    float x = 0, y = 0;
};

// Scaled radial deadzone: inputs with magnitude <= deadzone map to zero, the
// remainder is rescaled so output magnitude spans (0, 1].
Stick applyRadialDeadzone(float x, float y, float deadzone);

}  // namespace pb
