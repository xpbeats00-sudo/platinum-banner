#include "destiny_settings.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "pbl/bindings.h"
#include "pbl/json.h"
#include "win_util.h"

namespace pbl_settings {
namespace {

using pblw::narrow;
using pblw::widen;

constexpr wchar_t kClass[] = L"PlatinumBannerDestinySettings";
constexpr int kIdSave = 201, kIdCancel = 202, kIdResetKeys = 203, kIdFirstKey = 300;

struct Resolution {
    int w, h;
};
const Resolution kResolutions[] = {{1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {3840, 2160}};
const wchar_t* const kModes[] = {L"Windowed", L"Fullscreen", L"Fullscreen (Borderless)"};
const int kRates[] = {30, 60, 90, 120, 144, 165, 240, 0};  // 0 = uncapped

struct State {
    HWND window = nullptr, owner = nullptr;
    HFONT font = nullptr;
    std::wstring root;
    HWND resolution = nullptr, mode = nullptr, rate = nullptr, showFps = nullptr, renderFixes = nullptr;
    HWND lookSens = nullptr, aimSens = nullptr, invertY = nullptr, labels = nullptr, hint = nullptr;
    std::vector<HWND> keyButtons;
    std::map<std::string, std::string> keys;
    int capturing = -1;  // index into bindActions(), or -1
    pbl::Json json;
} s;

std::wstring settingsPath() { return s.root + L"\\gamedata\\destiny-pc.json"; }
std::wstring bindingsPath() { return s.root + L"\\build\\shadps4\\user\\input_config\\d1-pc.ini"; }

HWND add(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int cx, int cy, int id = 0) {
    HWND h = CreateWindowExW(wcscmp(cls, L"EDIT") == 0 ? WS_EX_CLIENTEDGE : 0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy,
                             s.window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(s.font), TRUE);
    return h;
}
HWND label(const wchar_t* text, int x, int y, int cx) { return add(L"STATIC", text, 0, x, y + 3, cx, 22); }
HWND combo(int x, int y, int cx) { return add(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP, x, y, cx, 300); }
HWND check(const wchar_t* text, int x, int y, int cx) { return add(L"BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP, x, y, cx, 24); }
void setCheck(HWND h, bool on) { SendMessageW(h, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); }
bool getCheck(HWND h) { return SendMessageW(h, BM_GETCHECK, 0, 0) == BST_CHECKED; }
std::string text(HWND h) {
    wchar_t buf[64] = L"";
    GetWindowTextW(h, buf, 64);
    return narrow(buf);
}

std::string jsonString(const char* key, const char* fallback = "") {
    const pbl::Json* v = s.json.find(key);
    return v && v->isString() ? v->asString() : fallback;
}
long long jsonInt(const char* key, long long fallback) {
    const pbl::Json* v = s.json.find(key);
    return v ? v->asInt(fallback) : fallback;
}
bool jsonBool(const char* key, bool fallback) {
    const pbl::Json* v = s.json.find(key);
    return v ? v->asBool(fallback) : fallback;
}

void refreshKeyButtons() {
    const auto& actions = pbl::bindActions();
    for (size_t i = 0; i < actions.size(); ++i) {
        const std::wstring t = static_cast<int>(i) == s.capturing ? L"Press a key\x2026" : widen(pbl::keyLabel(s.keys[actions[i].id]));
        SetWindowTextW(s.keyButtons[i], t.c_str());
    }
}

// One line describing this PC, so the choices above can be made against it.
std::wstring describePc(int& refreshOut) {
    std::wstring cpu;
    wchar_t name[128] = L"";
    DWORD size = sizeof name;
    if (RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString",
                     RRF_RT_REG_SZ, nullptr, name, &size) == ERROR_SUCCESS) {
        cpu = name;
        while (!cpu.empty() && cpu.back() == L' ') cpu.pop_back();
    }
    std::wstring gpus;
    DISPLAY_DEVICEW dev{};
    dev.cb = sizeof dev;
    std::vector<std::wstring> seen;
    for (DWORD i = 0; EnumDisplayDevicesW(nullptr, i, &dev, 0); ++i) {
        const std::wstring g = dev.DeviceString;
        if (g.empty() || std::find(seen.begin(), seen.end(), g) != seen.end()) continue;
        seen.push_back(g);
        gpus += (gpus.empty() ? L"" : L" + ") + g;
    }
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    std::wstring display;
    refreshOut = 0;
    if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) {
        refreshOut = static_cast<int>(mode.dmDisplayFrequency);
        display = std::to_wstring(mode.dmPelsWidth) + L" \x00D7 " + std::to_wstring(mode.dmPelsHeight) + L" at " +
                  std::to_wstring(mode.dmDisplayFrequency) + L" Hz";
    }
    return L"This PC: " + cpu + L"\n" + gpus + L"\nDisplay: " + display;
}

void load() {
    std::string err;
    s.json = pbl::Json::object();
    std::string raw = pblw::readFile(settingsPath());
    if (raw.size() >= 3 && raw.compare(0, 3, "\xEF\xBB\xBF") == 0) raw.erase(0, 3);
    pbl::Json parsed;
    if (!raw.empty() && pbl::Json::parse(raw, parsed, err) && parsed.isObject()) s.json = parsed;

    const int w = static_cast<int>(jsonInt("windowWidth", 1920)), h = static_cast<int>(jsonInt("windowHeight", 1080));
    int pick = 2;
    for (int i = 0; i < static_cast<int>(std::size(kResolutions)); ++i) {
        const std::wstring item = std::to_wstring(kResolutions[i].w) + L" \x00D7 " + std::to_wstring(kResolutions[i].h);
        SendMessageW(s.resolution, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
        if (kResolutions[i].w == w && kResolutions[i].h == h) pick = i;
    }
    SendMessageW(s.resolution, CB_SETCURSEL, pick, 0);

    const std::wstring mode = widen(jsonString("fullscreenMode", "Windowed"));
    pick = 0;
    for (int i = 0; i < static_cast<int>(std::size(kModes)); ++i) {
        SendMessageW(s.mode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kModes[i]));
        if (mode == kModes[i]) pick = i;
    }
    SendMessageW(s.mode, CB_SETCURSEL, pick, 0);

    const int rate = static_cast<int>(jsonInt("frameRate", 120));
    pick = 3;
    for (int i = 0; i < static_cast<int>(std::size(kRates)); ++i) {
        const std::wstring item = kRates[i] ? std::to_wstring(kRates[i]) + L" fps" : L"Uncapped";
        SendMessageW(s.rate, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()));
        if (kRates[i] == rate) pick = i;
    }
    SendMessageW(s.rate, CB_SETCURSEL, pick, 0);

    setCheck(s.showFps, jsonBool("showFps", false));
    setCheck(s.renderFixes, jsonBool("renderFixes", true));
    setCheck(s.invertY, jsonBool("mouseInvertY", false));
    setCheck(s.labels, jsonBool("keyboardPrompts", true));
    SetWindowTextW(s.lookSens, widen(jsonString("mouseLookSensitivity")).c_str());
    SetWindowTextW(s.aimSens, widen(jsonString("mouseAimSensitivity")).c_str());

    s.keys = pbl::parseBindings(pblw::readFile(bindingsPath()));
    refreshKeyButtons();
}

// A sensitivity box: empty (the default) or a positive number.
bool validSensitivity(const std::string& v) {
    if (v.empty()) return true;
    char* end = nullptr;
    const double d = std::strtod(v.c_str(), &end);
    return end && *end == '\0' && d > 0.0 && d <= 100.0;
}

bool save() {
    const std::string look = text(s.lookSens), aim = text(s.aimSens);
    if (!validSensitivity(look) || !validSensitivity(aim)) {
        MessageBoxW(s.window, L"Mouse sensitivity must be a number above 0 (for example 1 or 0.6), or empty for the default.",
                    L"Settings", MB_OK | MB_ICONWARNING);
        return false;
    }
    const Resolution r = kResolutions[SendMessageW(s.resolution, CB_GETCURSEL, 0, 0)];
    s.json["windowWidth"] = pbl::Json::number(r.w);
    s.json["windowHeight"] = pbl::Json::number(r.h);
    s.json["fullscreenMode"] = pbl::Json::string(narrow(kModes[SendMessageW(s.mode, CB_GETCURSEL, 0, 0)]));
    s.json["frameRate"] = pbl::Json::number(kRates[SendMessageW(s.rate, CB_GETCURSEL, 0, 0)]);
    s.json["showFps"] = pbl::Json::boolean(getCheck(s.showFps));
    s.json["renderFixes"] = pbl::Json::boolean(getCheck(s.renderFixes));
    s.json["mouseInvertY"] = pbl::Json::boolean(getCheck(s.invertY));
    s.json["keyboardPrompts"] = pbl::Json::boolean(getCheck(s.labels));
    s.json["mouseLookSensitivity"] = pbl::Json::string(look);
    s.json["mouseAimSensitivity"] = pbl::Json::string(aim);
    CreateDirectoryW((s.root + L"\\gamedata").c_str(), nullptr);
    bool ok = pblw::writeFile(settingsPath(), s.json.dump() + "\n");
    // The bindings file lives in the runtime's folder, which exists once the runtime is built.
    if (pblw::exists(s.root + L"\\build\\shadps4\\user\\input_config")) {
        ok = pblw::writeFile(bindingsPath(), pbl::writeBindingsIni(s.keys)) && ok;
        ok = pblw::writeFile(s.root + L"\\build\\shadps4\\user\\input_config\\d1-kbm-prompts.ini", pbl::writePromptLabelsIni(s.keys)) && ok;
    }
    if (!ok) MessageBoxW(s.window, L"The settings could not be written.", L"Settings", MB_OK | MB_ICONERROR);
    return ok;
}

void assignKey(const std::string& key) {
    const auto& actions = pbl::bindActions();
    const std::string id = actions[static_cast<size_t>(s.capturing)].id;
    // A key does one thing: the action that had this key takes the one being replaced.
    for (const auto& a : actions) {
        if (s.keys[a.id] == key && id != a.id) s.keys[a.id] = s.keys[id];
    }
    s.keys[id] = key;
}

LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        const int id = LOWORD(wp);
        const int count = static_cast<int>(pbl::bindActions().size());
        if (id >= kIdFirstKey && id < kIdFirstKey + count && HIWORD(wp) == BN_CLICKED) {
            s.capturing = id - kIdFirstKey;
            SetWindowTextW(s.hint, L"Press the key for this action. Esc cancels.");
            refreshKeyButtons();
            SetFocus(w);
        } else if (id == kIdResetKeys) {
            s.keys = pbl::parseBindings("");
            s.capturing = -1;
            refreshKeyButtons();
        } else if (id == kIdSave) {
            if (save()) DestroyWindow(w);
        } else if (id == kIdCancel) {
            DestroyWindow(w);
        }
        return 0;
    }
    case WM_CLOSE:
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        EnableWindow(s.owner, TRUE);
        SetForegroundWindow(s.owner);
        s = State{};
        return 0;
    default:
        return DefWindowProcW(w, msg, wp, lp);
    }
}

}  // namespace

HWND window() { return s.window; }

bool preTranslate(const MSG& msg) {
    if (!s.window || s.capturing < 0) return false;
    if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN) return false;
    const bool extended = (msg.lParam & (1 << 24)) != 0;
    unsigned vk = static_cast<unsigned>(msg.wParam);
    if (vk == VK_SHIFT) vk = MapVirtualKeyW((msg.lParam >> 16) & 0xFF, MAPVK_VSC_TO_VK_EX);  // left or right
    if (vk == VK_ESCAPE) {
        s.capturing = -1;
        SetWindowTextW(s.hint, L"Click a key to change it.");
    } else {
        const std::string key = pbl::keyNameFromVirtualKey(vk, extended);
        if (key.empty()) {
            SetWindowTextW(s.hint, L"That key cannot be used (Esc, F8, F10 and the mouse are reserved). Press another.");
            return true;
        }
        assignKey(key);
        s.capturing = -1;
        SetWindowTextW(s.hint, L"Click a key to change it.");
    }
    refreshKeyButtons();
    return true;
}

void open(HWND owner, const std::wstring& root, HFONT font) {
    if (s.window) {
        SetForegroundWindow(s.window);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = kClass;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        RegisterClassW(&wc);
        registered = true;
    }
    s.owner = owner;
    s.root = root;
    s.font = font;
    const int width = 760, height = 680;
    RECT o;
    GetWindowRect(owner, &o);
    s.window = CreateWindowExW(WS_EX_DLGMODALFRAME, kClass, L"Destiny settings", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                               o.left + (o.right - o.left - width) / 2, std::max(0L, o.top - 160), width, height, owner, nullptr,
                               GetModuleHandleW(nullptr), nullptr);
    if (!s.window) {
        const DWORD e = GetLastError();
        MessageBoxW(owner, (L"The settings window could not be opened (Windows error " + std::to_wstring(e) + L").").c_str(),
                    L"Settings", MB_OK | MB_ICONERROR);
        return;
    }

    const int lx = 24, fx = 170, fw = 170;
    int y = 20;
    label(L"DISPLAY", lx, y, 200);
    y += 30;
    label(L"Resolution", lx, y, 140);
    s.resolution = combo(fx, y, fw);
    y += 34;
    label(L"Window mode", lx, y, 140);
    s.mode = combo(fx, y, fw);
    y += 34;
    label(L"Frame rate target", lx, y, 140);
    s.rate = combo(fx, y, fw);
    y += 34;
    s.showFps = check(L"Show the frame rate", lx, y, 300);
    y += 28;
    s.renderFixes = check(L"Rendering fixes (glare stops at walls, reticle)", lx, y, 330);
    y += 44;
    label(L"MOUSE", lx, y, 200);
    y += 30;
    label(L"Look sensitivity", lx, y, 140);
    s.lookSens = add(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, fx, y, 80, 26);
    label(L"empty = default", fx + 90, y, 120);
    y += 34;
    label(L"Aim sensitivity", lx, y, 140);
    s.aimSens = add(L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, fx, y, 80, 26);
    y += 34;
    s.invertY = check(L"Invert vertical look", lx, y, 300);
    y += 28;
    s.labels = check(L"Show keyboard keys in the game's prompts", lx, y, 330);
    y += 44;
    int refresh = 0;
    const std::wstring pc = describePc(refresh);
    add(L"STATIC", pc.c_str(), 0, lx, y, 340, 70);
    y += 76;
    add(L"STATIC",
        L"The game was made for 30 fps. Menus reach 110\x2013" L"120 here; in busy fights the game's own code "
        L"runs slower, and the target is then lowered automatically.",
        0, lx, y, 340, 80);

    const int kx = 400, bx = 590;
    int ky = 20;
    label(L"KEYS", kx, ky, 200);
    ky += 30;
    const auto& actions = pbl::bindActions();
    for (size_t i = 0; i < actions.size(); ++i) {
        label(widen(actions[i].label).c_str(), kx, ky, 185);
        s.keyButtons.push_back(add(L"BUTTON", L"", BS_PUSHBUTTON | WS_TABSTOP, bx, ky, 140, 26, kIdFirstKey + static_cast<int>(i)));
        ky += 29;
    }
    s.hint = add(L"STATIC", L"Click a key to change it.", 0, kx, ky + 4, 330, 40);
    add(L"STATIC", L"The mouse looks, fires and aims. Esc opens the menu.", 0, kx, ky + 44, 330, 22);

    add(L"BUTTON", L"Reset keys", BS_PUSHBUTTON | WS_TABSTOP, lx, height - 86, 110, 32, kIdResetKeys);
    add(L"BUTTON", L"Save", BS_DEFPUSHBUTTON | WS_TABSTOP, width - 270, height - 86, 110, 32, kIdSave);
    add(L"BUTTON", L"Cancel", BS_PUSHBUTTON | WS_TABSTOP, width - 150, height - 86, 110, 32, kIdCancel);
    load();
    EnableWindow(owner, FALSE);
    ShowWindow(s.window, SW_SHOW);
}

}  // namespace pbl_settings
