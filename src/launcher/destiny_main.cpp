// Destiny.exe - stage R1 of docs/DEDICATED_RUNTIME_PLAN.md: one Windows program to double-click.
//
// It checks what the game needs, starts the local stand-in servers and the original client
// (the user's own PS4 build 56578 in the D1 Reimagined shadPS4 fork) with no console windows,
// shows a small start window until the game's own window appears, reports failures in a readable
// dialog, and stops everything it started when the game closes or the start is cancelled.
//
// What it is not: the game's code still runs on the fork's compatibility layer, and the start-up
// itself is still done by tools\pc-route\Play-Destiny.ps1 (which runs upstream's containment
// checks unchanged), as a hidden child inside a job object. Folding that into this program is R2+.
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <string>
#include <vector>

#include "pbl/session.h"

namespace {

constexpr wchar_t kClass[] = L"PlatinumBannerDestinyLauncher";
constexpr wchar_t kTitle[] = L"Destiny";
constexpr int kIdOrbit = 101, kIdMission = 102, kIdCancel = 103;
constexpr UINT_PTR kTimer = 1;
constexpr char kLabAddress[] = "10.77.0.2";

enum class Phase { Choose, Starting, Playing };

struct App {
    std::wstring root;
    std::wstring logPath;
    HWND window = nullptr, status = nullptr, detail = nullptr, orbit = nullptr, mission = nullptr, cancel = nullptr;
    HFONT titleFont = nullptr, textFont = nullptr;
    HANDLE job = nullptr, process = nullptr;
    Phase phase = Phase::Choose;
    ULONGLONG startedAt = 0;
    bool gameSeen = false;
    int exitCode = 0;
} app;

std::wstring widen(std::string_view s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
std::string narrow(std::wstring_view w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}
bool exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Whole file as bytes (shared with writers); empty when it cannot be read.
std::string readFile(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return {};
    std::string out;
    char buf[65536];
    DWORD got = 0;
    while (ReadFile(f, buf, sizeof buf, &got, nullptr) && got) out.append(buf, got);
    CloseHandle(f);
    return out;
}

// The project folder: the nearest folder at or above the program that holds the start script.
std::wstring findRoot() {
    wchar_t exe[MAX_PATH * 4];
    GetModuleFileNameW(nullptr, exe, static_cast<DWORD>(std::size(exe)));
    std::wstring dir = exe;
    for (int i = 0; i < 6; ++i) {
        const size_t cut = dir.find_last_of(L"\\/");
        if (cut == std::wstring::npos) break;
        dir.resize(cut);
        if (exists(dir + L"\\tools\\pc-route\\Play-Destiny.ps1")) return dir;
    }
    return {};
}

std::wstring findPowerShell() {
    const std::wstring own = app.root + L"\\.toolchains\\pwsh-7.7.0\\pwsh.exe";
    if (exists(own)) return own;
    wchar_t found[MAX_PATH * 2];
    if (SearchPathW(nullptr, L"pwsh.exe", nullptr, static_cast<DWORD>(std::size(found)), found, nullptr)) return found;
    return {};
}

std::vector<DWORD> processesNamed(std::initializer_list<const wchar_t*> names) {
    std::vector<DWORD> ids;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return ids;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) {
        for (const wchar_t* n : names) {
            if (_wcsicmp(e.szExeFile, n) == 0) ids.push_back(e.th32ProcessID);
        }
    }
    CloseHandle(snap);
    return ids;
}

struct FindWindowState {
    const std::vector<DWORD>* ids;
    HWND found;
};
BOOL CALLBACK findGameWindow(HWND w, LPARAM p) {
    auto* s = reinterpret_cast<FindWindowState*>(p);
    DWORD pid = 0;
    GetWindowThreadProcessId(w, &pid);
    if (!IsWindowVisible(w) || GetWindow(w, GW_OWNER) != nullptr) return TRUE;
    if (std::find(s->ids->begin(), s->ids->end(), pid) == s->ids->end()) return TRUE;
    RECT r{};
    GetWindowRect(w, &r);
    if (r.right - r.left < 320 || r.bottom - r.top < 200) return TRUE;
    s->found = w;
    return FALSE;
}
HWND gameWindow() {
    const auto ids = processesNamed({L"shadps4.exe"});
    if (ids.empty()) return nullptr;
    FindWindowState s{&ids, nullptr};
    EnumWindows(findGameWindow, reinterpret_cast<LPARAM>(&s));
    return s.found;
}

void setStatus(const wchar_t* line, const wchar_t* detail = L"") {
    SetWindowTextW(app.status, line);
    SetWindowTextW(app.detail, detail);
}
void showChoice(bool choosing) {
    ShowWindow(app.orbit, choosing ? SW_SHOW : SW_HIDE);
    ShowWindow(app.mission, choosing ? SW_SHOW : SW_HIDE);
    ShowWindow(app.cancel, choosing ? SW_HIDE : SW_SHOW);
}
void fail(const std::wstring& text) {
    MessageBoxW(app.window, text.c_str(), L"Destiny could not start", MB_OK | MB_ICONERROR);
}

// Everything that can be checked before anything is started. Empty = ready.
std::wstring preflight(const std::wstring& shell) {
    if (shell.empty()) return L"PowerShell 7 (pwsh.exe) was not found.\n\nExpected at .toolchains\\pwsh-7.7.0\\pwsh.exe.";
    if (!exists(app.root + L"\\build\\shadps4\\shadps4.exe")) {
        return L"The game runtime has not been built.\n\nBuild it with tools\\build-shadps4.ps1.";
    }
    if (!exists(app.root + L"\\gamedata\\packages")) {
        return L"Your game data was not found.\n\nExpected the package files in gamedata\\packages.";
    }
    if (!processesNamed({L"shadps4.exe", L"d1-responder.exe", L"shadnet-server.exe", L"d1-activity-host.exe"}).empty()) {
        return L"Destiny or its local servers are already running.\n\nClose the game window, wait a few seconds and try again.";
    }
    // The game's server names must point at this PC's lab address, or the client would look for
    // the real (closed) services. Upstream's own start script enforces this too; checking here
    // gives a readable message instead of a script error.
    const std::string wanted = readFile(app.root + L"\\third_party\\d1reimagined-source\\tools\\ps4_setup\\d1-hosts.txt");
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    const std::string hosts = readFile(std::wstring(sys) + L"\\drivers\\etc\\hosts");
    const auto names = pbl::parseRedirectNames(wanted);
    if (!names.empty()) {
        const auto missing = pbl::missingRedirects(hosts, names, kLabAddress);
        if (!missing.empty()) {
            return L"The local network for Destiny is not switched on (" + std::to_wstring(missing.size()) + L" of " +
                   std::to_wstring(names.size()) +
                   L" server names are not redirected to this PC).\n\nRight-click tools\\pc-route\\Enable-D1LabNetwork.cmd "
                   L"and choose \"Run as administrator\", then start Destiny again.";
        }
    }
    return {};
}

void stopEverything() {
    if (app.job) {
        TerminateJobObject(app.job, 1);
        CloseHandle(app.job);
        app.job = nullptr;
    }
    if (app.process) {
        CloseHandle(app.process);
        app.process = nullptr;
    }
}

void start(bool missionOne) {
    const std::wstring shell = findPowerShell();
    const std::wstring problem = preflight(shell);
    if (!problem.empty()) {
        fail(problem);
        return;
    }
    std::string cmd = pbl::quoteArg(narrow(shell)) + " -NoProfile -ExecutionPolicy Bypass -File " +
                      pbl::quoteArg(narrow(app.root + L"\\tools\\pc-route\\Play-Destiny.ps1"));
    if (missionOne) cmd += " -Session guardian-rises";
    std::wstring wide = widen(cmd);

    SECURITY_ATTRIBUTES inherit{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE log = CreateFileW(app.logPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, nullptr);

    app.job = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;  // nothing outlives this program
    SetInformationJobObject(app.job, JobObjectExtendedLimitInformation, &limits, sizeof limits);

    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = nul;
    si.hStdOutput = log;
    si.hStdError = log;
    PROCESS_INFORMATION pi{};
    const BOOL ok = CreateProcessW(nullptr, wide.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr,
                                   app.root.c_str(), &si, &pi);
    const DWORD error = GetLastError();
    if (log != INVALID_HANDLE_VALUE) CloseHandle(log);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!ok) {
        stopEverything();
        fail(L"The start script could not be run (Windows error " + std::to_wstring(error) + L").");
        return;
    }
    AssignProcessToJobObject(app.job, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    app.process = pi.hProcess;
    app.phase = Phase::Starting;
    app.startedAt = GetTickCount64();
    app.gameSeen = false;
    showChoice(false);
    setStatus(L"Starting the local servers\x2026", missionOne ? L"Mission 1: A Guardian Rises" : L"Orbit, with the Director open");
    SetTimer(app.window, kTimer, 500, nullptr);
}

void tick() {
    if (!app.process) return;
    const bool ended = WaitForSingleObject(app.process, 0) == WAIT_OBJECT_0;
    HWND game = ended ? nullptr : gameWindow();
    if (game) {
        if (!app.gameSeen) {
            app.gameSeen = true;
            app.phase = Phase::Playing;
            ShowWindow(app.window, SW_HIDE);
            SetForegroundWindow(game);
        }
        wchar_t title[64] = L"";
        GetWindowTextW(game, title, static_cast<int>(std::size(title)));
        if (wcscmp(title, kTitle) != 0) SetWindowTextW(game, kTitle);
    } else if (!ended && !app.gameSeen) {
        const ULONGLONG seconds = (GetTickCount64() - app.startedAt) / 1000;
        const bool emulator = !processesNamed({L"shadps4.exe"}).empty();
        const std::wstring line = (emulator ? L"Starting the game\x2026  " : L"Starting the local servers\x2026  ") +
                                  std::to_wstring(seconds) + L" s";
        SetWindowTextW(app.status, line.c_str());
    }
    if (!ended) return;

    KillTimer(app.window, kTimer);
    DWORD code = 0;
    GetExitCodeProcess(app.process, &code);
    stopEverything();  // also ends anything the script left behind
    if (!app.gameSeen || code != 0) {
        const std::string tail = pbl::lastLines(readFile(app.logPath), 14);
        ShowWindow(app.window, SW_SHOW);
        fail((app.gameSeen ? L"The session ended with an error.\n\n" : L"The game did not start.\n\n") + widen(tail) +
             L"\n\nFull log: " + app.logPath);
        app.exitCode = 1;
        if (!app.gameSeen) {  // let the player fix the cause and try again
            app.phase = Phase::Choose;
            showChoice(true);
            setStatus(L"Choose where to start", L"");
            return;
        }
    }
    DestroyWindow(app.window);
}

LRESULT CALLBACK wndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND:
        if (LOWORD(wp) == kIdOrbit) start(false);
        if (LOWORD(wp) == kIdMission) start(true);
        if (LOWORD(wp) == kIdCancel) SendMessageW(w, WM_CLOSE, 0, 0);
        return 0;
    case WM_TIMER:
        tick();
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, reinterpret_cast<HWND>(lp) == app.detail ? RGB(150, 160, 175) : RGB(235, 238, 243));
        return static_cast<LRESULT>(GetClassLongPtrW(w, GCLP_HBRBACKGROUND));
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT r;
        GetClientRect(w, &r);
        r.top = 26;
        r.bottom = 86;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(255, 255, 255));
        HGDIOBJ old = SelectObject(dc, app.titleFont);
        DrawTextW(dc, L"D E S T I N Y", -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
        SelectObject(dc, old);
        EndPaint(w, &ps);
        return 0;
    }
    case WM_CLOSE:
        KillTimer(w, kTimer);
        stopEverything();
        DestroyWindow(w);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(w, msg, wp, lp);
    }
}

HWND child(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int cx, int cy, int id) {
    HWND h = CreateWindowExW(0, cls, text, WS_CHILD | style, x, y, cx, cy, app.window,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleW(nullptr), nullptr);
    SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(app.textFont), TRUE);
    return h;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    // One launcher at a time.
    HANDLE once = CreateMutexW(nullptr, TRUE, L"Local\\PlatinumBannerDestinyLauncher");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"Destiny is already starting or running.", kTitle, MB_OK | MB_ICONINFORMATION);
        return 1;
    }
    app.root = findRoot();
    if (app.root.empty()) {
        MessageBoxW(nullptr,
                    L"Destiny.exe must stay inside the Platinum Banner folder (it looks for tools\\pc-route\\Play-Destiny.ps1 "
                    L"in the folders above it).",
                    L"Destiny could not start", MB_OK | MB_ICONERROR);
        return 1;
    }
    CreateDirectoryW((app.root + L"\\gamedata").c_str(), nullptr);
    app.logPath = app.root + L"\\gamedata\\destiny-launcher.log";

    WNDCLASSW wc{};
    wc.lpfnWndProc = wndProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClass;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(18, 22, 30));
    RegisterClassW(&wc);

    const int width = 520, height = 300;
    const int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
    app.window = CreateWindowExW(0, kClass, kTitle, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, x, y, width, height,
                                 nullptr, nullptr, instance, nullptr);
    app.titleFont = CreateFontW(34, 0, 0, 0, FW_LIGHT, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    app.textFont = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    RECT client;
    GetClientRect(app.window, &client);
    const int cw = client.right;
    app.status = child(L"STATIC", L"Choose where to start", SS_CENTER | WS_VISIBLE, 0, 104, cw, 24, 0);
    app.detail = child(L"STATIC", L"", SS_CENTER | WS_VISIBLE, 0, 130, cw, 22, 0);
    app.orbit = child(L"BUTTON", L"Play (orbit)", BS_DEFPUSHBUTTON | WS_VISIBLE | WS_TABSTOP, cw / 2 - 215, 176, 205, 40, kIdOrbit);
    app.mission = child(L"BUTTON", L"Mission 1: A Guardian Rises", BS_PUSHBUTTON | WS_VISIBLE | WS_TABSTOP, cw / 2 + 10, 176, 205, 40,
                        kIdMission);
    app.cancel = child(L"BUTTON", L"Cancel", BS_PUSHBUTTON, cw / 2 - 60, 180, 120, 34, kIdCancel);
    ShowWindow(app.window, SW_SHOW);

    // Destiny.exe --orbit / --mission1 starts at once (for shortcuts).
    int argc = 0;
    if (LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc)) {
        for (int i = 1; i < argc; ++i) {
            if (_wcsicmp(argv[i], L"--orbit") == 0) PostMessageW(app.window, WM_COMMAND, kIdOrbit, 0);
            if (_wcsicmp(argv[i], L"--mission1") == 0) PostMessageW(app.window, WM_COMMAND, kIdMission, 0);
        }
        LocalFree(argv);
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(app.window, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    stopEverything();
    if (once) CloseHandle(once);
    return app.exitCode;
}
