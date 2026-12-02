// Platinum Banner - platform window abstraction.
// No OS headers leak through this interface; the renderer receives the native
// handle as an opaque pointer.
#pragma once

#include <memory>
#include <string>

#include "pb/input.h"

namespace pb::platform {

struct WindowDesc {
    std::string title = "Platinum Banner";
    int width = 1280;   // client area, pixels
    int height = 720;
    bool visible = true;
};

class Window {
public:
    // Throws std::runtime_error on failure.
    static std::unique_ptr<Window> create(const WindowDesc& desc);
    virtual ~Window() = default;

    // Resets per-frame input, drains the OS message queue and polls the
    // gamepad. Returns false once the window has been closed.
    virtual bool pump() = 0;

    virtual void* nativeHandle() const = 0;  // HWND
    virtual int width() const = 0;           // current client size
    virtual int height() const = 0;
    virtual bool minimized() const = 0;
    // True once after each client-size change.
    virtual bool consumeResized() = 0;

    virtual const InputState& input() const = 0;
    virtual void setMouseCaptured(bool captured) = 0;
    virtual void setTitle(const std::string& title) = 0;
    // Borderless fullscreen on the monitor the window is on; false restores
    // the previous windowed placement.
    virtual void setFullscreen(bool fullscreen) = 0;
    virtual bool fullscreen() const = 0;
    virtual void requestClose() = 0;
};

}  // namespace pb::platform
