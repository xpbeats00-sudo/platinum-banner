#include "pb/window.h"

#include <windows.h>
#include <windowsx.h>
#include <xinput.h>

#include <stdexcept>
#include <vector>

#include "pb/log.h"

namespace pb::platform {
namespace {

const wchar_t* kClassName = L"PlatinumBannerWindow";

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

bool mapKey(WPARAM vk, LPARAM lparam, Key& out) {
    switch (vk) {
        case 'W': out = Key::W; return true;
        case 'A': out = Key::A; return true;
        case 'S': out = Key::S; return true;
        case 'D': out = Key::D; return true;
        case 'Q': out = Key::Q; return true;
        case 'E': out = Key::E; return true;
        case 'R': out = Key::R; return true;
        case 'F': out = Key::F; return true;
        case 'C': out = Key::C; return true;
        case 'G': out = Key::G; return true;
        case 'I': out = Key::I; return true;
        case 'M': out = Key::M; return true;
        case '1': out = Key::Digit1; return true;
        case '2': out = Key::Digit2; return true;
        case '3': out = Key::Digit3; return true;
        case VK_SPACE: out = Key::Space; return true;
        case VK_CONTROL:
            // Bit 24 = extended key = right ctrl; only left is mapped.
            if (lparam & (1 << 24)) return false;
            out = Key::LeftCtrl; return true;
        case VK_SHIFT: out = Key::LeftShift; return true;
        case VK_MENU:
            if (lparam & (1 << 24)) return false;
            out = Key::LeftAlt; return true;
        case VK_ESCAPE: out = Key::Escape; return true;
        case VK_RETURN: out = Key::Enter; return true;
        case VK_TAB: out = Key::Tab; return true;
        case VK_UP: out = Key::Up; return true;
        case VK_DOWN: out = Key::Down; return true;
        case VK_LEFT: out = Key::Left; return true;
        case VK_RIGHT: out = Key::Right; return true;
        case VK_F1: out = Key::F1; return true;
        case VK_F2: out = Key::F2; return true;
        case VK_F3: out = Key::F3; return true;
        case VK_F4: out = Key::F4; return true;
        case VK_F5: out = Key::F5; return true;
        case VK_F9: out = Key::F9; return true;
        case VK_F11: out = Key::F11; return true;
        default: return false;
    }
}

std::uint16_t mapPadButtons(WORD b) {
    std::uint16_t r = 0;
    if (b & XINPUT_GAMEPAD_A) r |= PadA;
    if (b & XINPUT_GAMEPAD_B) r |= PadB;
    if (b & XINPUT_GAMEPAD_X) r |= PadX;
    if (b & XINPUT_GAMEPAD_Y) r |= PadY;
    if (b & XINPUT_GAMEPAD_LEFT_SHOULDER) r |= PadLB;
    if (b & XINPUT_GAMEPAD_RIGHT_SHOULDER) r |= PadRB;
    if (b & XINPUT_GAMEPAD_BACK) r |= PadBack;
    if (b & XINPUT_GAMEPAD_START) r |= PadStart;
    if (b & XINPUT_GAMEPAD_LEFT_THUMB) r |= PadLS;
    if (b & XINPUT_GAMEPAD_RIGHT_THUMB) r |= PadRS;
    if (b & XINPUT_GAMEPAD_DPAD_UP) r |= PadDUp;
    if (b & XINPUT_GAMEPAD_DPAD_DOWN) r |= PadDDown;
    if (b & XINPUT_GAMEPAD_DPAD_LEFT) r |= PadDLeft;
    if (b & XINPUT_GAMEPAD_DPAD_RIGHT) r |= PadDRight;
    return r;
}

class Win32Window final : public Window {
public:
    explicit Win32Window(const WindowDesc& desc) {
        instance_ = GetModuleHandleW(nullptr);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.style = CS_HREDRAW | CS_VREDRAW;
        wc.lpfnWndProc = &Win32Window::wndProcThunk;
        wc.hInstance = instance_;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.lpszClassName = kClassName;
        if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            throw std::runtime_error("RegisterClassExW failed");
        }

        const DWORD style = WS_OVERLAPPEDWINDOW;
        RECT rc{0, 0, desc.width, desc.height};
        AdjustWindowRectEx(&rc, style, FALSE, 0);
        hwnd_ = CreateWindowExW(0, kClassName, widen(desc.title).c_str(), style,
                                CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left,
                                rc.bottom - rc.top, nullptr, nullptr, instance_, this);
        if (!hwnd_) throw std::runtime_error("CreateWindowExW failed");

        RECT client{};
        GetClientRect(hwnd_, &client);
        width_ = client.right - client.left;
        height_ = client.bottom - client.top;

        // Relative mouse motion, unaffected by pointer acceleration.
        RAWINPUTDEVICE rid{};
        rid.usUsagePage = 0x01;  // generic desktop
        rid.usUsage = 0x02;      // mouse
        rid.hwndTarget = hwnd_;
        if (!RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
            log::warn("RegisterRawInputDevices failed (error {}); mouse look disabled", GetLastError());
        }

        if (desc.visible) {
            ShowWindow(hwnd_, SW_SHOW);
            UpdateWindow(hwnd_);
        }
    }

    ~Win32Window() override {
        setMouseCaptured(false);
        if (hwnd_) {
            SetWindowLongPtrW(hwnd_, GWLP_USERDATA, 0);
            DestroyWindow(hwnd_);
        }
        UnregisterClassW(kClassName, instance_);
    }

    bool pump() override {
        input_.beginFrame();
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                open_ = false;
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        pollGamepad();
        return open_;
    }

    void* nativeHandle() const override { return hwnd_; }
    int width() const override { return width_; }
    int height() const override { return height_; }
    bool minimized() const override { return minimized_; }
    bool consumeResized() override {
        const bool r = resized_;
        resized_ = false;
        return r;
    }
    const InputState& input() const override { return input_; }

    void setMouseCaptured(bool captured) override {
        if (captured == input_.mouseCaptured) return;
        input_.mouseCaptured = captured;
        if (captured) {
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            POINT tl{rc.left, rc.top}, br{rc.right, rc.bottom};
            ClientToScreen(hwnd_, &tl);
            ClientToScreen(hwnd_, &br);
            const RECT clip{tl.x, tl.y, br.x, br.y};
            ClipCursor(&clip);
            SetCapture(hwnd_);
            ShowCursor(FALSE);
        } else {
            ClipCursor(nullptr);
            ReleaseCapture();
            ShowCursor(TRUE);
        }
    }

    void setTitle(const std::string& title) override { SetWindowTextW(hwnd_, widen(title).c_str()); }

    void setFullscreen(bool on) override {
        if (on == fullscreen_) return;
        const bool wasCaptured = input_.mouseCaptured;
        if (wasCaptured) setMouseCaptured(false);
        if (on) {
            windowedPlacement_.length = sizeof(windowedPlacement_);
            GetWindowPlacement(hwnd_, &windowedPlacement_);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            GetMonitorInfoW(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &mi);
            SetWindowLongPtrW(hwnd_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
            SetWindowPos(hwnd_, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        } else {
            SetWindowLongPtrW(hwnd_, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
            SetWindowPlacement(hwnd_, &windowedPlacement_);
            SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
        fullscreen_ = on;
        log::info("display mode: {}", on ? "borderless fullscreen" : "windowed");
        if (wasCaptured) setMouseCaptured(true);
    }
    bool fullscreen() const override { return fullscreen_; }
    void requestClose() override { PostMessageW(hwnd_, WM_CLOSE, 0, 0); }

private:
    static LRESULT CALLBACK wndProcThunk(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<const CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        }
        auto* self = reinterpret_cast<Win32Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (self) return self->wndProc(hwnd, msg, wp, lp);
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
            case WM_CLOSE:
                open_ = false;
                PostQuitMessage(0);
                return 0;
            case WM_SIZE: {
                minimized_ = (wp == SIZE_MINIMIZED);
                const int w = LOWORD(lp), h = HIWORD(lp);
                if (!minimized_ && w > 0 && h > 0 && (w != width_ || h != height_)) {
                    width_ = w;
                    height_ = h;
                    resized_ = true;
                }
                return 0;
            }
            case WM_KILLFOCUS:
                input_.clearAll();
                setMouseCaptured(false);
                return 0;
            case WM_KEYDOWN:
            case WM_SYSKEYDOWN:
            case WM_KEYUP:
            case WM_SYSKEYUP: {
                Key k;
                if (mapKey(wp, lp, k)) {
                    input_.setKey(k, msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
                }
                // Let Alt+F4 and friends reach DefWindowProc.
                if (msg == WM_SYSKEYDOWN || msg == WM_SYSKEYUP) break;
                return 0;
            }
            case WM_LBUTTONDOWN: input_.setMouseButton(MouseButton::Left, true); return 0;
            case WM_LBUTTONUP:   input_.setMouseButton(MouseButton::Left, false); return 0;
            case WM_RBUTTONDOWN: input_.setMouseButton(MouseButton::Right, true); return 0;
            case WM_RBUTTONUP:   input_.setMouseButton(MouseButton::Right, false); return 0;
            case WM_MBUTTONDOWN: input_.setMouseButton(MouseButton::Middle, true); return 0;
            case WM_MBUTTONUP:   input_.setMouseButton(MouseButton::Middle, false); return 0;
            case WM_MOUSEWHEEL:
                input_.wheel += static_cast<float>(GET_WHEEL_DELTA_WPARAM(wp)) / WHEEL_DELTA;
                return 0;
            case WM_INPUT: {
                UINT size = 0;
                GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, nullptr, &size,
                                sizeof(RAWINPUTHEADER));
                if (size > 0) {
                    rawBuffer_.resize(size);
                    if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT,
                                        rawBuffer_.data(), &size,
                                        sizeof(RAWINPUTHEADER)) == size) {
                        const auto* raw = reinterpret_cast<const RAWINPUT*>(rawBuffer_.data());
                        if (raw->header.dwType == RIM_TYPEMOUSE &&
                            !(raw->data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
                            input_.mouseDeltaX += static_cast<float>(raw->data.mouse.lLastX);
                            input_.mouseDeltaY += static_cast<float>(raw->data.mouse.lLastY);
                        }
                    }
                }
                break;  // DefWindowProc must still see WM_INPUT for cleanup
            }
            default:
                break;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    void pollGamepad() {
        XINPUT_STATE st{};
        GamepadState& pad = input_.pad;
        if (XInputGetState(0, &st) != ERROR_SUCCESS) {
            pad = {};
            return;
        }
        if (!pad.connected) log::info("gamepad connected (XInput slot 0)");
        const auto norm = [](SHORT v) { return v < 0 ? v / 32768.0f : v / 32767.0f; };
        const Stick l = applyRadialDeadzone(norm(st.Gamepad.sThumbLX), norm(st.Gamepad.sThumbLY),
                                            XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE / 32767.0f);
        const Stick r = applyRadialDeadzone(norm(st.Gamepad.sThumbRX), norm(st.Gamepad.sThumbRY),
                                            XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE / 32767.0f);
        const auto trig = [](BYTE v) {
            const float t = XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
            return v <= t ? 0.0f : (v - t) / (255.0f - t);
        };
        pad.connected = true;
        pad.leftX = l.x;
        pad.leftY = l.y;
        pad.rightX = r.x;
        pad.rightY = r.y;
        pad.leftTrigger = trig(st.Gamepad.bLeftTrigger);
        pad.rightTrigger = trig(st.Gamepad.bRightTrigger);
        input_.setPadButtons(mapPadButtons(st.Gamepad.wButtons));
    }

    HINSTANCE instance_ = nullptr;
    HWND hwnd_ = nullptr;
    int width_ = 0, height_ = 0;
    bool open_ = true;
    bool resized_ = false;
    bool minimized_ = false;
    bool fullscreen_ = false;
    WINDOWPLACEMENT windowedPlacement_{};
    InputState input_;
    std::vector<BYTE> rawBuffer_;
};

}  // namespace

std::unique_ptr<Window> Window::create(const WindowDesc& desc) {
    // Per-monitor DPI awareness so the client size is in real pixels.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    return std::make_unique<Win32Window>(desc);
}

}  // namespace pb::platform
