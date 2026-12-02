// Destiny.exe - the Settings window: display, frame rate, mouse and key bindings.
#pragma once

#include <windows.h>

#include <string>

namespace pbl_settings {

// Opens the window (one at a time) over `owner`. Settings are saved to gamedata\destiny-pc.json
// and build\shadps4\user\input_config\d1-pc.ini under `root`; they apply at the next start.
void open(HWND owner, const std::wstring& root, HFONT font);

// Call for every message before dispatching: returns true when the message was a key press
// taken for a binding that is being set.
bool preTranslate(const MSG& msg);

// The settings window, or null: for IsDialogMessage.
HWND window();

}  // namespace pbl_settings
