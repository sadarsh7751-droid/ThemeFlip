#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "ThemeWindows.h"

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    themeflip::Mode applied = themeflip::Mode::Dark;
    std::wstring error;
    if (!themeflip::ToggleTheme(applied, error)) {
        MessageBoxW(nullptr, error.c_str(), L"ThemeFlip — Theme switch failed",
                    MB_ICONERROR | MB_OK);
        return 1;
    }
    return 0;
}
