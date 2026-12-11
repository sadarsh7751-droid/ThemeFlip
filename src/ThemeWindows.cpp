#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "ThemeWindows.h"

namespace themeflip {
namespace {
constexpr wchar_t kPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
constexpr wchar_t kApps[] = L"AppsUseLightTheme";
constexpr wchar_t kSystem[] = L"SystemUsesLightTheme";

struct ValueBackup {
    bool existed = false;
    DWORD value = 0;
};

std::wstring Explain(LSTATUS code, const wchar_t* action) {
    wchar_t* details = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                   FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, static_cast<DWORD>(code),
                   0, reinterpret_cast<LPWSTR>(&details), 0, nullptr);
    std::wstring result(action);
    result += L" (Windows error ";
    result += std::to_wstring(code);
    result += L")";
    if (details) {
        result += L": ";
        result += details;
        LocalFree(details);
    }
    return result;
}

bool ReadOne(const wchar_t* name, bool defaultLight, bool& light,
             ValueBackup* backup, std::wstring& error) {
    DWORD value = 0;
    DWORD bytes = sizeof(value);
    DWORD type = 0;
    LSTATUS status = RegGetValueW(HKEY_CURRENT_USER, kPath, name,
                                 RRF_RT_REG_DWORD, &type, &value, &bytes);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        light = defaultLight;
        if (backup) *backup = {false, 0};
        return true;
    }
    if (status != ERROR_SUCCESS) {
        error = Explain(status, L"Unable to read Windows theme preference");
        return false;
    }
    if (value != 0 && value != 1) {
        error = L"Windows theme preference contains an unexpected value.";
        return false;
    }
    light = (value == 1);
    if (backup) *backup = {true, value};
    return true;
}

LSTATUS WriteOne(HKEY key, const wchar_t* name, DWORD value) {
    return RegSetValueExW(key, name, 0, REG_DWORD,
                          reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

void RestoreOne(HKEY key, const wchar_t* name, const ValueBackup& backup) {
    if (backup.existed) (void)WriteOne(key, name, backup.value);
    else (void)RegDeleteValueW(key, name);
}

} // namespace

void BroadcastColorChange() {
    DWORD_PTR result = 0;
    // Do not hang on third-party windows that aren't processing messages.
    (void)SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                              reinterpret_cast<LPARAM>(L"ImmersiveColorSet"),
                              SMTO_ABORTIFHUNG | SMTO_NORMAL, 750, &result);
}

bool ReadTheme(Snapshot& out, std::wstring& error) {
    error.clear();
    return ReadOne(kApps, true, out.appsLight, nullptr, error) &&
           ReadOne(kSystem, false, out.systemLight, nullptr, error);
}

bool SetTheme(Mode mode, std::wstring& error, ThemeNotification notify) {
    error.clear();
    if (mode == Mode::Mixed) {
        error = L"Choose Light or Dark, not Mixed.";
        return false;
    }

    // Preserve the originals for rollback on a partial write failure.
    bool oldApps = true;
    bool oldSystem = false;
    ValueBackup appsBackup, systemBackup;
    if (!ReadOne(kApps, true, oldApps, &appsBackup, error) ||
        !ReadOne(kSystem, false, oldSystem, &systemBackup, error)) return false;

    HKEY key = nullptr;
    DWORD disposition = 0;
    LSTATUS status = RegCreateKeyExW(HKEY_CURRENT_USER, kPath, 0, nullptr,
                                    REG_OPTION_NON_VOLATILE, KEY_SET_VALUE,
                                    nullptr, &key, &disposition);
    if (status != ERROR_SUCCESS) {
        error = Explain(status, L"Unable to open Windows personalization settings");
        return false;
    }

    const DWORD light = mode == Mode::Light ? 1u : 0u;
    status = WriteOne(key, kApps, light);
    if (status == ERROR_SUCCESS) {
        status = WriteOne(key, kSystem, light);
        if (status != ERROR_SUCCESS) {
            RestoreOne(key, kApps, appsBackup);
            RestoreOne(key, kSystem, systemBackup);
        }
    }
    RegCloseKey(key);

    if (status != ERROR_SUCCESS) {
        error = Explain(status, L"Unable to update Windows color preferences");
        return false;
    }
    notify();
    return true;
}

bool ToggleTheme(Mode& resultingMode, std::wstring& error, ThemeNotification notify) {
    Snapshot current;
    if (!ReadTheme(current, error)) return false;
    resultingMode = NextMode(current);
    return SetTheme(resultingMode, error, notify);
}

} // namespace themeflip
