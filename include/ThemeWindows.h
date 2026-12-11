#pragma once

#include "ThemeDecision.h"
#include <string>

namespace themeflip {

// All writes are per-user, require no elevation, and change only the two
// Windows personalization color-mode values. No background process is used.
bool ReadTheme(Snapshot& out, std::wstring& error);
void BroadcastColorChange();
using ThemeNotification = void (*)();
bool SetTheme(Mode mode, std::wstring& error, ThemeNotification notify = BroadcastColorChange);
bool ToggleTheme(Mode& resultingMode, std::wstring& error, ThemeNotification notify = BroadcastColorChange);

} // namespace themeflip
