#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "PanelDrawing.h"
#include <objidl.h>
#include <gdiplus.h>
#include <memory>
#include <vector>
#include <cmath>

using namespace Gdiplus;

namespace panel {
namespace {

Color Ink(DWORD rgb) {
    return Color(0xff000000u | rgb);
}
Color SystemInk(int index) {
    Color color;
    color.SetFromCOLORREF(GetSysColor(index));
    return color;
}

struct Palette {
    Color page, text, muted, surface, edge, accent, tint, hover, down, action, onAction;
};

Palette Colors(const Appearance& view) {
    if (view.highContrast) {
        const Color bg = SystemInk(COLOR_WINDOW), fg = SystemInk(COLOR_WINDOWTEXT);
        const Color hi = SystemInk(COLOR_HIGHLIGHT), onHi = SystemInk(COLOR_HIGHLIGHTTEXT);
        return {bg, fg, fg, bg, fg, hi, bg, bg, bg, hi, onHi};
    }
    if (view.dark) {
        return {Ink(0x191820), Ink(0xf5f2fc), Ink(0xc5bed5), Ink(0x25232e), Ink(0x80788e), Ink(0xc0aaff),
                Ink(0x342d46), Ink(0x373241), Ink(0x443a54), Ink(0xbda5fc), Ink(0x25183f)};
    }
    return {Ink(0xf9f8fc), Ink(0x272333), Ink(0x615b70), Ink(0xffffff), Ink(0x928c9f), Ink(0x6843ab),
            Ink(0xf3edfc), Ink(0xf0edf6), Ink(0xe5ddf1), Ink(0x6843ab), Ink(0xffffff)};
}

void RoundedPath(GraphicsPath& path, const RectF& r, REAL radius) {
    const REAL d = radius * 2;
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
}

void Box(Graphics& g, RectF rect, REAL radius, Color fill) {
    GraphicsPath path;
    RoundedPath(path, rect, radius);
    SolidBrush brush(fill);
    g.FillPath(&brush, &path);
}

void Outline(Graphics& g, RectF rect, REAL radius, Color line, REAL weight) {
    GraphicsPath path;
    RoundedPath(path, rect, radius);
    Pen pen(line, weight);
    g.DrawPath(&pen, &path);
}

void Label(Graphics& g, const wchar_t* value, RectF rect, REAL size, Color ink, bool semibold = false,
           StringAlignment align = StringAlignmentNear) {
    FontFamily family(semibold ? L"Segoe UI Semibold" : L"Segoe UI");
    Font font(&family, size, FontStyleRegular, UnitPixel);
    SolidBrush brush(ink);
    StringFormat format(StringFormat::GenericTypographic());
    format.SetAlignment(align);
    format.SetLineAlignment(StringAlignmentCenter);
    format.SetFormatFlags(StringFormatFlagsNoWrap);
    g.DrawString(value, -1, &font, rect, &format, &brush);
}

Color Blend(Color day, Color night, float amount) {
    const auto channel = [amount](BYTE a, BYTE b) {
        return static_cast<BYTE>(std::lround(a + (b - a) * amount));
    };
    return Color(255, channel(day.GetR(), night.GetR()), channel(day.GetG(), night.GetG()),
                 channel(day.GetB(), night.GetB()));
}

Color Fade(Color color, float opacity) {
    return Color(static_cast<BYTE>(std::lround(255 * opacity)), color.GetR(), color.GetG(),
                 color.GetB());
}

// A single banner-sized bitmap, with its paths, fonts and brushes prepared once per transition.
class BannerCanvas {
  public:
    const int width, height;
    const UINT dpi;
    BannerCanvas(int pixelsX, int pixelsY, UINT resolution)
        : width(pixelsX), height(pixelsY), dpi(resolution), w(pixelsX * 96.0f / resolution),
          h(pixelsY * 96.0f / resolution), pixels(static_cast<size_t>(width) * height),
          bitmap(width, height, width * 4, PixelFormat32bppPARGB,
                 reinterpret_cast<BYTE*>(pixels.data())),
          g(&bitmap), sky(PointF(0, 0), PointF(w, h * .3f), Ink(0xffffff), Ink(0x000000)),
          regular(L"Segoe UI"), semibold(L"Segoe UI Semibold"),
          caption(&regular, 14, FontStyleRegular, UnitPixel),
          title(&semibold, 35, FontStyleRegular, UnitPixel), format(StringFormat::GenericTypographic()) {
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        g.SetPageUnit(UnitPixel);
        const float scale = static_cast<float>(dpi) / 96;
        g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        format.SetLineAlignment(StringAlignmentCenter);
        format.SetFormatFlags(StringFormatFlagsNoWrap);
        RoundedPath(frame, RectF(1, 1, w - 2, h - 2), 17);
        farHill.AddBezier(w * .38f, h + 1, w * .60f, h - 5, w * .75f, 52.0f, w, 64.0f);
        farHill.AddLine(w, 64.0f, w, h + 1);
        farHill.CloseFigure();
        nearHill.AddBezier(w * .57f, h + 1, w * .73f, h - 8, w * .89f, 69.0f, w, 83.0f);
        nearHill.AddLine(w, 83.0f, w, h + 1);
        nearHill.CloseFigure();
        crescent.AddBezier(31, 2, 11, -1, -1, 14, 3, 30);
        crescent.AddBezier(3, 30, 8, 50, 34, 55, 47, 34);
        crescent.AddBezier(47, 34, 24, 41, 15, 17, 31, 2);
        crescent.CloseFigure();
        for (int i = 0; i < 8; ++i) {
            const float angle = i * .7853981634f, x = std::cos(angle), y = std::sin(angle);
            rays.StartFigure();
            rays.AddLine(x * 16, y * 16, x * 20, y * 20);
        }
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        const PointF points[] = {{0, -1}, {.23f, -.23f}, {1, 0},  {.23f, .23f},
                                 {0, 1},  {-.23f, .23f}, {-1, 0}, {-.23f, -.23f}};
        star.AddPolygon(points, 8);
    }

    void Draw(HDC dc, const Appearance& view, SkyPose pose) {
        const Palette palette = Colors(view);
        g.Clear(palette.page);
        const float t = pose.night;
        const auto clipped = g.Save();
        g.SetClip(&frame);
        if (!view.highContrast) {
            sky.SetLinearColors(Blend(Ink(0xf1eafa), Ink(0x302841), t),
                                Blend(Ink(0xd9caef), Ink(0x544073), t));
            g.FillPath(&sky, &frame);
        }
        const float sx = w - 151 + 88 * pose.sun, sy = 37 + 63 * pose.sun * pose.sun;
        const float mx = w - 73 + 80 * pose.moon, my = 34 + 55 * pose.moon * pose.moon;
        if (view.known && t < 1) {
            const auto saved = g.Save();
            g.TranslateTransform(sx, sy);
            const auto sunColor = view.highContrast ? palette.text : Ink(0xaa630c);
            if (!view.highContrast) {
                brush.SetColor(Fade(Ink(0xffdfa3), .36f * (1 - t)));
                g.FillEllipse(&brush, -24.5f, -24.5f, 49.0f, 49.0f);
            }
            pen.SetColor(Fade(sunColor, 1 - t));
            pen.SetWidth(1.8f);
            g.DrawPath(&pen, &rays);
            brush.SetColor(Fade(view.highContrast ? palette.text : Ink(0xffcb65), 1 - t));
            g.FillEllipse(&brush, -11.5f, -11.5f, 23.0f, 23.0f);
            g.DrawEllipse(&pen, -11.5f, -11.5f, 23.0f, 23.0f);
            g.Restore(saved);
        }
        if (view.known && t > 0) {
            brush.SetColor(Fade(view.highContrast ? palette.text : Ink(0xfff0d8), t));
            auto saved = g.Save();
            g.TranslateTransform(mx - 18, my - 18);
            g.ScaleTransform(.75f, .75f);
            g.FillPath(&brush, &crescent);
            g.Restore(saved);
            const struct {
                float x, y, r, brightness;
            } stars[] = {{-43, -10, 2.4f, .72f}, {32, -12, 3.5f, .93f}, {44, 7, 1.8f, .65f}};
            for (const auto& s : stars) {
                saved = g.Save();
                g.TranslateTransform(mx + s.x, my + s.y);
                g.ScaleTransform(s.r, s.r);
                brush.SetColor(Fade(view.highContrast ? palette.text : Ink(0xe9dcff), t * s.brightness));
                g.FillPath(&brush, &star);
                g.Restore(saved);
            }
        }
        if (!view.highContrast) {
            brush.SetColor(Blend(Ink(0xcab6e3), Ink(0x594678), t));
            g.FillPath(&brush, &farHill);
            brush.SetColor(Blend(Ink(0xb69dd6), Ink(0x71608e), t));
            g.FillPath(&brush, &nearHill);
        }
        g.Restore(clipped);
        if (view.highContrast) {
            pen.SetColor(palette.text);
            pen.SetWidth(2);
            g.DrawPath(&pen, &frame);
        }
        // Keep the actual mode readable through twilight; never dissolve overlapping labels.
        const bool paleInk = t > .65f;
        brush.SetColor(view.highContrast ? palette.text : (paleInk ? Ink(0xf1ebfa) : Ink(0x332b40)));
        g.DrawString(L"Current appearance", -1, &caption, RectF(21, 19, w - 160, 24), &format, &brush);
        brush.SetColor(view.highContrast ? palette.text : (paleInk ? Ink(0xfffbff) : Ink(0x201a2b)));
        g.DrawString(view.known ? ModeName(view.mode) : L"Unavailable", -1, &title,
                     RectF(19, 42, w - 155, 52), &format, &brush);
        g.Flush(FlushIntentionSync);
        SetDIBitsToDevice(dc, 0, 0, width, height, 0, 0, 0, height, pixels.data(), &info,
                          DIB_RGB_COLORS);
    }

  private:
    const float w, h;
    std::vector<DWORD> pixels;
    BITMAPINFO info{};
    Bitmap bitmap;
    Graphics g;
    GraphicsPath frame, farHill, nearHill, rays, crescent, star;
    LinearGradientBrush sky;
    SolidBrush brush{Ink(0xffffff)};
    Pen pen{Ink(0xffffff), 2};
    FontFamily regular, semibold;
    Font caption, title;
    StringFormat format;
};

std::unique_ptr<BannerCanvas> movingCanvas;
// Miniature Windows surfaces let the user compare the two choices in either theme.
void Preview(Graphics& g, RectF r, bool night, const Appearance& view, const Palette& p) {
    Color stage = night ? Ink(0x302a3c) : Ink(0xe6def2);
    Color window = night ? Ink(0x473d55) : Ink(0xfefcff);
    Color sidebar = night ? Ink(0x62546f) : Ink(0xd7c9e4);
    Color line = night ? Ink(0xaa98be) : Ink(0xab98bc);
    if (view.highContrast) {
        stage = p.page;
        window = p.surface;
        sidebar = p.muted;
        line = p.text;
    }
    Box(g, r, 7, stage);
    const REAL x = r.X + 15, y = r.Y + 7, width = r.Width - 30, height = r.Height - 14;
    Box(g, RectF(x, y, width, height), 4, window);
    if (view.highContrast)
        Outline(g, RectF(x, y, width, height), 4, p.text, 1);
    Box(g, RectF(x + 4, y + 4, 19, height - 8), 2, sidebar);
    Box(g, RectF(x + 30, y + 7, width * .36f, 3), 1.5f, line);
    Box(g, RectF(x + 30, y + 15, width * .54f, 3), 1.5f, sidebar);
}

void DrawControl(Graphics& g, REAL w, REAL h, ControlId id, const Appearance& view, ButtonState state,
                 const Palette& p) {
    const bool isAction = id == Flip;
    const bool selected = view.known && ((id == Light && view.mode == themeflip::Mode::Light) ||
                                         (id == Dark && view.mode == themeflip::Mode::Dark));
    const RectF face(2, 2, w - 4, h - 4);
    const REAL dy = state.pressed ? 1.5f : 0;
    if (isAction) {
        Color fill = p.action;
        if (!view.highContrast && state.hot)
            fill = view.dark ? Ink(0xccb7ff) : Ink(0x593894);
        if (!view.highContrast && state.pressed)
            fill = view.dark ? Ink(0xae96eb) : Ink(0x492c80);
        Box(g, face, 11, fill);
        Label(g, L"Flip theme now", RectF(24, dy, w - 24, h), 16, p.onAction, true,
              StringAlignmentCenter);
        const REAL x = w / 2 - 66, y = h / 2 + dy;
        Pen pen(p.onAction, 1.7f);
        pen.SetLineJoin(LineJoinRound);
        const PointF top[] = {{x, y - 3}, {x + 14, y - 3}, {x + 10, y - 7}};
        const PointF bottom[] = {{x + 14, y + 3}, {x, y + 3}, {x + 4, y + 7}};
        g.DrawLines(&pen, top, 3);
        g.DrawLines(&pen, bottom, 3);
    } else {
        Color fill = selected ? p.tint : p.surface;
        if (state.hot)
            fill = p.hover;
        if (state.pressed)
            fill = p.down;
        Box(g, face, 12, fill);
        Outline(g, face, 12, (selected || state.hot) ? p.accent : p.edge,
                selected || state.hot ? 2.0f : 1.0f);
        Preview(g, RectF(15, 14 + dy, w - 30, 48), id == Dark, view, p);
        Label(g, id == Light ? L"Light" : L"Dark", RectF(16, 69 + dy, w - 60, 29), 18, p.text, true);
        const RectF radio(w - 37, 76 + dy, 16, 16);
        Pen ring(selected ? p.accent : p.edge, 1.5f);
        g.DrawEllipse(&ring, radio);
        if (selected) {
            SolidBrush dot(p.accent);
            g.FillEllipse(&dot, radio.X + 3.5f, radio.Y + 3.5f, 9.0f, 9.0f);
        }
    }
    if (state.focused || (view.highContrast && isAction && (state.hot || state.pressed))) {
        Outline(g, RectF(6, 6, w - 12, h - 12), isAction ? 7.0f : 8.0f, isAction ? p.onAction : p.text,
                2);
    }
}

} // namespace

void ReleaseBannerBuffer() {
    movingCanvas.reset();
}

void PaintBanner(HDC dc, int width, int height, UINT dpi, const Appearance& view, SkyPose pose,
                 bool moving) {
    if (width <= 0 || height <= 0)
        return;
    if (!moving) {
        BannerCanvas canvas(width, height, dpi);
        canvas.Draw(dc, view, pose);
        return;
    }
    if (!movingCanvas || movingCanvas->width != width || movingCanvas->height != height ||
        movingCanvas->dpi != dpi)
        movingCanvas = std::make_unique<BannerCanvas>(width, height, dpi);
    movingCanvas->Draw(dc, view, pose);
}
COLORREF Background(const Appearance& view) {
    return Colors(view).page.ToCOLORREF();
}
COLORREF Foreground(const Appearance& view) {
    return Colors(view).text.ToCOLORREF();
}

const wchar_t* ModeName(themeflip::Mode mode) {
    if (mode == themeflip::Mode::Light)
        return L"Light mode";
    if (mode == themeflip::Mode::Dark)
        return L"Dark mode";
    return L"Mixed mode";
}

void Paint(HDC dc, int width, int height, UINT dpi, ControlId id, const Appearance& view,
           ButtonState button) {
    if (width <= 0 || height <= 0)
        return;
    if (id == Summary) {
        PaintBanner(dc, width, height, dpi, view, SkyPose::Rest(view.dark), false);
        return;
    }
    Bitmap buffer(width, height, PixelFormat32bppPARGB);
    const REAL scale = static_cast<REAL>(dpi) / 96;
    const REAL w = static_cast<REAL>(width) / scale, h = static_cast<REAL>(height) / scale;
    {
        Graphics g(&buffer);
        g.SetPageUnit(UnitPixel);
        g.ScaleTransform(scale, scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        const Palette p = Colors(view);
        g.Clear(p.page);
        if (id == Heading)
            Label(g, L"Choose a mode", RectF(1, 0, w - 2, h), 17, p.text, true);
        else
            DrawControl(g, w, h, id, view, button, p);
    }
    Graphics target(dc);
    target.SetPageUnit(UnitPixel);
    target.DrawImage(&buffer, Rect(0, 0, width, height), 0, 0, width, height, UnitPixel);
}

} // namespace panel
