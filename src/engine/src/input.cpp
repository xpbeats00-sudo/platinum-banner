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

void InputState::beginFrame() {
    pressed.fill(false);
    mouseDeltaX = 0;
    mouseDeltaY = 0;
    wheel = 0;
}

void InputState::clearAll() {
    down.fill(false);
    pressed.fill(false);
    mouseDown.fill(false);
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

}  // namespace pb
