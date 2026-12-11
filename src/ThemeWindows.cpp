#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <ktmw32.h>
#include <sddl.h>
#include <memory>
#include <type_traits>
#include "ThemeWindows.h"

namespace themeflip {
#ifdef THEMEFLIP_REGISTRY_TEST
const wchar_t* RegistryTestPath();
bool RegistryTestRejectSecondWrite();
#endif
namespace {
const wchar_t* SettingsPath() {
#ifdef THEMEFLIP_REGISTRY_TEST
    return RegistryTestPath();
#else
    return L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
#endif
}
constexpr wchar_t kApps[] = L"AppsUseLightTheme";
constexpr wchar_t kSystem[] = L"SystemUsesLightTheme";

using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;
using RegistryKey = std::unique_ptr<std::remove_pointer_t<HKEY>, decltype(&RegCloseKey)>;

// Serialize the entire read/decide/write sequence for this user, including
// across Windows sessions. Release ownership on every exit path.
struct UpdateLock {
    Handle mutex{nullptr, CloseHandle};
    bool owned = false;
    ~UpdateLock() {
        if (owned) ReleaseMutex(mutex.get());
    }

    LSTATUS Acquire() {
        alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE]{};
        DWORD bytes = 0;
        if (!GetTokenInformation(GetCurrentProcessToken(), TokenUser, buffer, sizeof(buffer), &bytes))
            return GetLastError();
        const auto* user = reinterpret_cast<const TOKEN_USER*>(buffer);
        wchar_t* sid = nullptr;
        if (!ConvertSidToStringSidW(user->User.Sid, &sid))
            return GetLastError();
        const std::unique_ptr<wchar_t, decltype(&LocalFree)> sidText(sid, LocalFree);
#ifdef THEMEFLIP_REGISTRY_TEST
        const std::wstring name = std::wstring(L"Global\\ThemeFlip.RegistryTest.") + sidText.get();
#else
        const std::wstring name = std::wstring(L"Global\\ThemeFlip.AppearanceUpdate.") + sidText.get();
#endif
        mutex.reset(CreateMutexW(nullptr, FALSE, name.c_str()));
        if (!mutex) return GetLastError();
        const DWORD result = WaitForSingleObject(mutex.get(), 2000);
        owned = result == WAIT_OBJECT_0 || result == WAIT_ABANDONED;
        if (owned) return ERROR_SUCCESS;
        return result == WAIT_TIMEOUT ? ERROR_TIMEOUT : GetLastError();
    }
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

bool ReadOne(HKEY key, const wchar_t* subkey, const wchar_t* name, bool defaultLight,
             bool& light, std::wstring& error) {
    DWORD value = 0;
    DWORD bytes = sizeof(value);
    LSTATUS status = RegGetValueW(key, subkey, name,
                                 RRF_RT_REG_DWORD, nullptr, &value, &bytes);
    if (status == ERROR_FILE_NOT_FOUND || status == ERROR_PATH_NOT_FOUND) {
        light = defaultLight;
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
    return true;
}

LSTATUS WriteOne(HKEY key, const wchar_t* name, DWORD value) {
    return RegSetValueExW(key, name, 0, REG_DWORD,
                          reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

bool ReadPair(HKEY key, const wchar_t* subkey, Snapshot& out, std::wstring& error) {
    Snapshot snapshot;
    if (!ReadOne(key, subkey, kApps, true, snapshot.appsLight, error) ||
        !ReadOne(key, subkey, kSystem, false, snapshot.systemLight, error))
        return false;
    out = snapshot;
    return true;
}

bool ApplyTheme(bool toggle, Mode& mode, std::wstring& error) {
    UpdateLock lock;
    const LSTATUS locked = lock.Acquire();
    if (locked != ERROR_SUCCESS) {
        error = Explain(locked, L"Unable to acquire the Windows theme update lock");
        return false;
    }

    const HANDLE raw = CreateTransaction(nullptr, nullptr, 0, 0, 0, 0, nullptr);
    if (raw == INVALID_HANDLE_VALUE) {
        error = Explain(GetLastError(), L"Unable to start a Windows theme transaction");
        return false;
    }
    // Windows discards uncommitted writes when the transaction handle closes.
    const Handle transaction(raw, CloseHandle);
    HKEY opened = nullptr;
    LSTATUS status = RegCreateKeyTransactedW(
        HKEY_CURRENT_USER, SettingsPath(), 0, nullptr, REG_OPTION_NON_VOLATILE,
        KEY_QUERY_VALUE | KEY_SET_VALUE, nullptr, &opened, nullptr, transaction.get(), nullptr);
    if (status != ERROR_SUCCESS) {
        error = Explain(status, L"Unable to open Windows personalization settings");
        return false;
    }
    const RegistryKey key(opened, RegCloseKey);
    Snapshot current;
    if (!ReadPair(key.get(), nullptr, current, error))
        return false;

    const Mode chosen = toggle ? NextMode(current) : mode;
    const DWORD light = chosen == Mode::Light ? 1u : 0u;
    status = WriteOne(key.get(), kApps, light);
    if (status == ERROR_SUCCESS) {
#ifdef THEMEFLIP_REGISTRY_TEST
        if (RegistryTestRejectSecondWrite())
            status = ERROR_ACCESS_DENIED;
        else
#endif
            status = WriteOne(key.get(), kSystem, light);
    }
    if (status != ERROR_SUCCESS) {
        error = Explain(status, L"Unable to update Windows color preferences");
        return false;
    }
    if (!CommitTransaction(transaction.get())) {
        error = Explain(GetLastError(), L"Unable to commit Windows color preferences");
        return false;
    }
    mode = chosen;
    return true;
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
    UpdateLock lock;
    const LSTATUS locked = lock.Acquire();
    if (locked != ERROR_SUCCESS) {
        error = Explain(locked, L"Unable to read Windows theme preferences");
        return false;
    }
    return ReadPair(HKEY_CURRENT_USER, SettingsPath(), out, error);
}

bool SetTheme(Mode mode, std::wstring& error, ThemeNotification notify) {
    error.clear();
    if (mode == Mode::Mixed) {
        error = L"Choose Light or Dark, not Mixed.";
        return false;
    }
    if (!ApplyTheme(false, mode, error)) return false;
    notify();
    return true;
}

bool ToggleTheme(Mode& resultingMode, std::wstring& error, ThemeNotification notify) {
    error.clear();
    if (!ApplyTheme(true, resultingMode, error)) return false;
    notify();
    return true;
}

} // namespace themeflip
