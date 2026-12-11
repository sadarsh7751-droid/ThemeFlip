#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "ThemeWindows.h"

#include <atomic>
#include <functional>
#include <iostream>
#include <thread>

namespace {
const std::wstring path = L"Software\\ThemeFlip.RegistryTest-" + std::to_wstring(GetCurrentProcessId());
std::atomic<int> notifications{0};
bool rejectSecondWrite = false;

void Notify() { ++notifications; }

bool Check(bool condition, const char* label, const std::wstring& error = {}) {
    if (!condition) std::wcerr << L"Registry regression failed: " << label << L" " << error << L'\n';
    return condition;
}

bool CheckMode(themeflip::Mode expected) {
    themeflip::Snapshot state;
    std::wstring error;
    const bool read = themeflip::ReadTheme(state, error);
    return Check(read && themeflip::Identify(state) == expected, "registry values", error);
}

struct Cleanup {
    ~Cleanup() { (void)RegDeleteKeyW(HKEY_CURRENT_USER, path.c_str()); }
};
}




namespace themeflip {
const wchar_t* RegistryTestPath() { return path.c_str(); }
bool RegistryTestRejectSecondWrite() { return rejectSecondWrite; }
}

int main() {
    using namespace themeflip;
    // Refuse to overwrite an existing key, including a leftover from a reused PID.
    HKEY existing = nullptr;
    const LSTATUS opened = RegOpenKeyExW(HKEY_CURRENT_USER, path.c_str(), 0, KEY_READ, &existing);
    if (opened == ERROR_SUCCESS) {
        RegCloseKey(existing);
        return 1;
    }
    if (!Check(opened == ERROR_FILE_NOT_FOUND || opened == ERROR_PATH_NOT_FOUND,
               "confirm the disposable key is absent"))
        return 1;
    const Cleanup cleanup;
    std::wstring error;
    const bool initialized = SetTheme(Mode::Light, error, Notify);
    if (!Check(initialized, "initialize the disposable registry key", error) ||
        !CheckMode(Mode::Light))
        return 1;

    notifications = 0;
    rejectSecondWrite = true;
    const bool failed = !SetTheme(Mode::Dark, error, Notify);
    rejectSecondWrite = false;
    if (!Check(failed && !error.empty() && notifications == 0, "failed write and no notification") ||
        !CheckMode(Mode::Light))
        return 1;

    std::atomic<int> ready{0};
    std::atomic<bool> go{false};
    Mode first = Mode::Mixed, second = Mode::Mixed;
    bool succeeded[2]{};
    std::wstring errors[2];
    auto toggle = [&](int index, Mode& result) {
        ++ready;
        while (!go.load()) std::this_thread::yield();
        succeeded[index] = ToggleTheme(result, errors[index], Notify);
    };
    std::thread a(toggle, 0, std::ref(first));
    std::thread b(toggle, 1, std::ref(second));
    while (ready.load() != 2) std::this_thread::yield();
    go = true;
    a.join();
    b.join();
    if (!Check(succeeded[0], "first concurrent toggle", errors[0]) ||
        !Check(succeeded[1], "second concurrent toggle", errors[1]) ||
        !Check(first != second && notifications == 2, "both toggles took effect") ||
        !CheckMode(Mode::Light))
        return 1;

    std::cout << "Registry tests passed: atomic rollback and concurrent toggles.\n";
    return 0;
}
