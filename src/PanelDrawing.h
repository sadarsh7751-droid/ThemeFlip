#pragma once

#include <windows.h>
#include "ThemeDecision.h"
#include "SkyTransition.h"

namespace panel {

constexpr int Width = 464;
constexpr int Height = 374;
enum ControlId { Light = 101, Dark, Flip, Summary, Heading };

struct Appearance {
    themeflip::Mode mode;
    bool dark;
    bool highContrast;
    bool known = true;
};

struct ButtonState {
    bool hot = false;
    bool pressed = false;
    bool focused = false;
};

COLORREF Background(const Appearance& view);
COLORREF Foreground(const Appearance& view);
const wchar_t* ModeName(themeflip::Mode mode);
void PaintBanner(HDC dc, int width, int height, UINT dpi, const Appearance& view, SkyPose pose,
                 bool moving);
void ReleaseBannerBuffer();
void Paint(HDC dc, int width, int height, UINT dpi, ControlId id, const Appearance& view,
           ButtonState button = {});

} // namespace panel
