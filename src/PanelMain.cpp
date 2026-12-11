#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <string>
#include <chrono>
#include <atomic>
#include "PanelDrawing.h"
#include "ThemeWindows.h"

using themeflip::Mode;

namespace {
constexpr wchar_t kClass[] = L"ThemeFlipNativePanel";
constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
UINT gDpi = USER_DEFAULT_SCREEN_DPI;
panel::Appearance gView{Mode::Mixed, false, false};
HWND gHot = nullptr;
HWND gReceivingFocus = nullptr;
HANDLE gFrameTimer = nullptr;
panel::SkyTransition gTransition;
panel::SkyPose gPose = panel::SkyPose::Rest(false);
bool gApplying = false;
PTP_WORK gNotificationWork = nullptr;
enum class Delivery { Idle, Sending, Pending };
std::atomic<Delivery> gDelivery{Delivery::Idle};

// A slow recipient of WM_SETTINGCHANGE must not block drawing or the next click.
// Multiple writes during one broadcast need only one more notification.
void CALLBACK DeliverNotifications(PTP_CALLBACK_INSTANCE, void*, PTP_WORK) {
    for (;;) {
        gDelivery.store(Delivery::Sending);
        themeflip::BroadcastColorChange();
        auto expected = Delivery::Sending;
        if (gDelivery.compare_exchange_strong(expected, Delivery::Idle))
            return;
    }
}

void NotifyDesktop() {
    if (!gNotificationWork)
        gNotificationWork = CreateThreadpoolWork(DeliverNotifications, nullptr, nullptr);
    if (!gNotificationWork) {
        themeflip::BroadcastColorChange();
        return;
    }
    if (gDelivery.exchange(Delivery::Pending) == Delivery::Idle)
        SubmitThreadpoolWork(gNotificationWork);
}

double NowMs() {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now().time_since_epoch()).count();
}

void StopMotion() {
    if (gFrameTimer) {
        CancelWaitableTimer(gFrameTimer);
        CloseHandle(gFrameTimer);
        gFrameTimer = nullptr;
    }
    gPose = panel::SkyPose::Rest(gView.dark);
    panel::ReleaseBannerBuffer();
}

bool MotionAllowed(HWND window) {
    BOOL enabled = FALSE;
    return !gView.highContrast && IsWindowVisible(window) && !IsIconic(window) &&
           SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &enabled, 0) && enabled;
}

void ScheduleFrame() {
    constexpr double frameMs = 1000.0 / 60.0;
    const double elapsed = NowMs() - gTransition.start;
    const double next = std::min(gTransition.duration, (std::floor(elapsed / frameMs) + 1) * frameMs);
    LARGE_INTEGER relative{};
    relative.QuadPart = -std::max(1LL, static_cast<long long>((next - elapsed) * 10000));
    if (!SetWaitableTimer(gFrameTimer, &relative, 0, nullptr, nullptr, FALSE))
        StopMotion();
}

void BeginMotion() {
    if (!gFrameTimer) {
        constexpr DWORD access = TIMER_MODIFY_STATE | SYNCHRONIZE;
        gFrameTimer =
            CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, access);
        if (!gFrameTimer)
            gFrameTimer = CreateWaitableTimerExW(nullptr, nullptr, 0, access);
    }
    if (!gFrameTimer) {
        StopMotion();
        return;
    }
    gTransition.Begin(gPose, gView.dark, NowMs());
    gPose = gTransition.from;
    ScheduleFrame();
}

void Frame(HWND window) {
    const double now = NowMs();
    const bool finished = now >= gTransition.start + gTransition.duration;
    gPose = gTransition.At(now);
    const HWND banner = GetDlgItem(window, panel::Summary);
    RedrawWindow(banner, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    if (finished)
        StopMotion();
    else {
        ScheduleFrame();
        if (!gFrameTimer)
            InvalidateRect(banner, nullptr, FALSE);
    }
}

struct Control {
    panel::ControlId id;
    const wchar_t* type;
    const wchar_t* name;
    DWORD style;
    RECT bounds; // Edges in 96-DPI units, relative to the client area.
};

constexpr Control kControls[] = {
    {panel::Summary, L"STATIC", L"Current appearance", SS_NOPREFIX, {20, 12, 444, 124}},
    {panel::Heading, L"STATIC", L"Choose a mode", SS_NOPREFIX, {20, 140, 444, 168}},
    {panel::Light, L"BUTTON", L"Light", BS_RADIOBUTTON | WS_GROUP | WS_TABSTOP, {20, 174, 226, 286}},
    {panel::Dark, L"BUTTON", L"Dark", BS_RADIOBUTTON, {238, 174, 444, 286}},
    {panel::Flip,
     L"BUTTON",
     L"Flip theme now",
     BS_PUSHBUTTON | WS_GROUP | WS_TABSTOP,
     {20, 304, 444, 354}}};

int Pixels(LONG logical) {
    return MulDiv(logical, static_cast<int>(gDpi), USER_DEFAULT_SCREEN_DPI);
}

void Layout(HWND window) {
    for (const auto& control : kControls) {
        const auto& r = control.bounds;
        const int x = Pixels(r.left), y = Pixels(r.top);
        MoveWindow(GetDlgItem(window, control.id), x, y, Pixels(r.right) - x, Pixels(r.bottom) - y,
                   TRUE);
    }
}

void UpdateCaption(HWND window) {
    const BOOL dark = gView.dark && !gView.highContrast;
    if (FAILED(DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark)))) {
        (void)DwmSetWindowAttribute(window, 19, &dark, sizeof(dark)); // Early Windows 10.
    }
    const auto corners = DWMWCP_ROUND;
    (void)DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &corners, sizeof(corners));
    const COLORREF face = gView.highContrast ? DWMWA_COLOR_DEFAULT : panel::Background(gView);
    const COLORREF text = gView.highContrast ? DWMWA_COLOR_DEFAULT : panel::Foreground(gView);
    (void)DwmSetWindowAttribute(window, DWMWA_CAPTION_COLOR, &face, sizeof(face));
    (void)DwmSetWindowAttribute(window, DWMWA_TEXT_COLOR, &text, sizeof(text));
}

void SyncSelection(HWND window, bool initial) {
    for (const auto id : {panel::Light, panel::Dark}) {
        const HWND radio = GetDlgItem(window, id);
        const bool checked = gView.known && ((id == panel::Light && gView.mode == Mode::Light) ||
                                             (id == panel::Dark && gView.mode == Mode::Dark));
        SendMessageW(radio, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
        const bool tabStop =
            checked || (id == panel::Light && (!gView.known || gView.mode == Mode::Mixed));
        const LONG_PTR style = GetWindowLongPtrW(radio, GWL_STYLE);
        SetWindowLongPtrW(radio, GWL_STYLE,
                          tabStop ? style | WS_TABSTOP : style & ~LONG_PTR(WS_TABSTOP));
        if (!initial)
            NotifyWinEvent(EVENT_OBJECT_STATECHANGE, radio, OBJID_CLIENT, CHILDID_SELF);
    }
    const HWND summary = GetDlgItem(window, panel::Summary);
    const std::wstring name = std::wstring(L"Current appearance: ") +
                              (gView.known ? panel::ModeName(gView.mode) : L"Unavailable");
    SetWindowTextW(summary, name.c_str());
    if (!initial)
        NotifyWinEvent(EVENT_OBJECT_NAMECHANGE, summary, OBJID_CLIENT, CHILDID_SELF);
}

void Refresh(HWND window, bool initial = false, bool snap = false, bool systemColors = false) {
    if (gApplying)
        return; // Windows can call us back during its synchronous settings broadcast.
    const auto old = gView;
    themeflip::Snapshot snapshot;
    std::wstring error;
    const bool known = themeflip::ReadTheme(snapshot, error);
    gView.known = known;
    if (known) {
        gView.mode = themeflip::Identify(snapshot);
        gView.dark = !snapshot.appsLight;
    }
    HIGHCONTRASTW hc{sizeof(hc)};
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0)) {
        gView.highContrast = (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
    }
    const bool changed = initial || old.known != known || old.mode != gView.mode ||
                         old.dark != gView.dark || old.highContrast != gView.highContrast ||
                         systemColors;
    const bool canAnimate = !initial && !snap && known && old.known && MotionAllowed(window);
    if (!canAnimate) {
        if (gFrameTimer)
            InvalidateRect(GetDlgItem(window, panel::Summary), nullptr, FALSE);
        StopMotion();
    }
    if (!changed)
        return;
    if (initial || old.known != known || old.mode != gView.mode)
        SyncSelection(window, initial);
    UpdateCaption(window);
    if (canAnimate && old.dark != gView.dark)
        BeginMotion();
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

void Apply(HWND window, int id) {
    std::wstring error;
    bool ok;
    gApplying = true;
    if (id == panel::Flip) {
        Mode applied;
        ok = themeflip::ToggleTheme(applied, error, NotifyDesktop);
    } else {
        ok = themeflip::SetTheme(id == panel::Light ? Mode::Light : Mode::Dark, error, NotifyDesktop);
    }
    gApplying = false;
    Refresh(window, false, !ok);
    if (!ok)
        MessageBoxW(window, error.c_str(), L"ThemeFlip — Could not change theme", MB_OK | MB_ICONERROR);
}

void PaintControl(HWND control, HDC dc) {
    RECT r{};
    GetClientRect(control, &r);
    const auto id = static_cast<panel::ControlId>(GetDlgCtrlID(control));
    if (id == panel::Summary) {
        panel::PaintBanner(dc, r.right, r.bottom, gDpi, gView, gPose, gFrameTimer != nullptr);
        return;
    }
    panel::ButtonState state;
    if (id == panel::Light || id == panel::Dark || id == panel::Flip) {
        state.hot = control == gHot;
        state.pressed = (SendMessageW(control, BM_GETSTATE, 0, 0) & BST_PUSHED) != 0;
        state.focused =
            control == GetFocus() && !(SendMessageW(control, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS);
    }
    panel::Paint(dc, r.right, r.bottom, gDpi, id, gView, state);
}

// The native control handles mouse capture, Space, radio state and accessibility.
// Only its pixels and the pointer-over feedback are customized here.
LRESULT CALLBACK ControlProc(HWND control, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR sub, DWORD_PTR) {
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(control, &ps);
        PaintControl(control, dc);
        EndPaint(control, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        PaintControl(control, reinterpret_cast<HDC>(wp));
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_MOUSEMOVE:
        if (gHot != control) {
            TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, control, 0};
            if (TrackMouseEvent(&track)) {
                gHot = control;
                InvalidateRect(control, nullptr, FALSE);
            }
        }
        break;
    case WM_MOUSELEAVE:
        if (gHot == control)
            gHot = nullptr;
        InvalidateRect(control, nullptr, FALSE);
        break;
    case WM_SETFOCUS: {
        // Focusing a radio by itself must never write a Windows preference.
        gReceivingFocus = control;
        const auto result = DefSubclassProc(control, msg, wp, lp);
        gReceivingFocus = nullptr;
        InvalidateRect(control, nullptr, FALSE);
        return result;
    }
    case WM_KILLFOCUS:
    case WM_UPDATEUISTATE:
    case BM_SETSTATE:
    case BM_SETCHECK:
    case BM_SETSTYLE: {
        const auto result = DefSubclassProc(control, msg, wp, lp);
        InvalidateRect(control, nullptr, FALSE);
        return result;
    }
    case WM_NCDESTROY:
        if (gHot == control)
            gHot = nullptr;
        RemoveWindowSubclass(control, ControlProc, sub);
        break;
    }
    return DefSubclassProc(control, msg, wp, lp);
}

void FillPage(HDC dc, const RECT& r) {
    SetDCBrushColor(dc, panel::Background(gView));
    FillRect(dc, &r, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
}

LRESULT CALLBACK WindowProc(HWND window, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        gDpi = GetDpiForWindow(window);
        auto instance = reinterpret_cast<LPCREATESTRUCTW>(lp)->hInstance;
        for (const auto& c : kControls) {
            const HWND child =
                CreateWindowExW(0, c.type, c.name, WS_CHILD | WS_VISIBLE | c.style, 0, 0, 0, 0, window,
                                reinterpret_cast<HMENU>(static_cast<INT_PTR>(c.id)), instance, nullptr);
            if (!child || !SetWindowSubclass(child, ControlProc, 1, 0))
                return -1;
        }
        Layout(window);
        Refresh(window, true);
        return 0;
    }
    case WM_COMMAND: {
        const int id = LOWORD(wp);
        if (HIWORD(wp) == BN_CLICKED && lp && reinterpret_cast<HWND>(lp) != gReceivingFocus &&
            (id == panel::Light || id == panel::Dark || id == panel::Flip)) {
            Apply(window, id);
            return 0;
        }
        break;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(window, &ps);
        FillPage(dc, ps.rcPaint);
        EndPaint(window, &ps);
        return 0;
    }
    case WM_PRINTCLIENT: {
        RECT r{};
        GetClientRect(window, &r);
        FillPage(reinterpret_cast<HDC>(wp), r);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        if (GetDlgItem(window, panel::Flip))
            Refresh(window, false, false, msg == WM_SYSCOLORCHANGE);
        break;
    case WM_SIZE:
        if (wp == SIZE_MINIMIZED)
            StopMotion();
        break;
    case WM_ACTIVATE:
        if (LOWORD(wp) != WA_INACTIVE && GetDlgItem(window, panel::Flip))
            Refresh(window);
        break;
    case WM_DPICHANGED: {
        gDpi = HIWORD(wp);
        const RECT& r = *reinterpret_cast<RECT*>(lp);
        SetWindowPos(window, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        Layout(window);
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
        return 0;
    }
    case WM_DESTROY:
        StopMotion();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, wp, lp);
}

bool HandleKey(HWND panelWindow, const MSG& msg) {
    if (msg.message != WM_KEYDOWN || (msg.hwnd != panelWindow && !IsChild(panelWindow, msg.hwnd)) ||
        GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_MENU) < 0)
        return false;
    const int current = GetDlgCtrlID(msg.hwnd);
    int target = 0;
    switch (msg.wParam) {
    case VK_ESCAPE:
        DestroyWindow(panelWindow);
        return true;
    case 'L':
        target = panel::Light;
        break;
    case 'D':
        target = panel::Dark;
        break;
    case 'T':
        target = panel::Flip;
        break;
    case VK_RETURN:
        if (current != panel::Light && current != panel::Dark && current != panel::Flip)
            return false;
        target = current;
        break;
    case VK_LEFT:
    case VK_RIGHT:
    case VK_UP:
    case VK_DOWN:
        if (current != panel::Light && current != panel::Dark)
            return false;
        target = current == panel::Light ? panel::Dark : panel::Light;
        break;
    default:
        return false;
    }
    if (!(msg.lParam & (1L << 30))) {
        SendMessageW(panelWindow, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
        HWND button = GetDlgItem(panelWindow, target);
        SetFocus(button);
        SendMessageW(button, BM_CLICK, 0, 0);
    }
    return true;
}

int RunPanel(HWND window) {
    for (;;) {
        const DWORD count = gFrameTimer ? 1 : 0;
        const DWORD wake = MsgWaitForMultipleObjectsEx(count, count ? &gFrameTimer : nullptr, INFINITE,
                                                       QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wake == WAIT_FAILED) {
            StopMotion();
            return 4;
        }
        if (count && wake == WAIT_OBJECT_0)
            Frame(window);
        MSG msg{};
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT)
                return static_cast<int>(msg.wParam);
            if (!HandleKey(window, msg) && !IsDialogMessageW(window, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    if (!InitCommonControlsEx(&controls))
        return 1;
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token = 0;
    if (Gdiplus::GdiplusStartup(&token, &input, nullptr) != Gdiplus::Ok) {
        MessageBoxW(nullptr, L"Windows graphics initialization failed.", L"ThemeFlip", MB_ICONERROR);
        return 1;
    }
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClass;
    if (!RegisterClassExW(&wc)) {
        Gdiplus::GdiplusShutdown(token);
        return 2;
    }

    gDpi = GetDpiForSystem();
    RECT frame{0, 0, Pixels(panel::Width), Pixels(panel::Height)};
    AdjustWindowRectExForDpi(&frame, kStyle, FALSE, WS_EX_APPWINDOW, gDpi);
    const int w = frame.right - frame.left, h = frame.bottom - frame.top;
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int x = work.left + (work.right - work.left - w) / 2,
              y = work.top + (work.bottom - work.top - h) / 2;
    HWND window = CreateWindowExW(WS_EX_APPWINDOW, kClass, L"ThemeFlip", kStyle, x, y, w, h, nullptr,
                                  nullptr, instance, nullptr);
    if (!window) {
        Gdiplus::GdiplusShutdown(token);
        return 3;
    }
    ShowWindow(window, show);
    UpdateWindow(window);
    const int result = RunPanel(window);
    if (gNotificationWork) {
        WaitForThreadpoolWorkCallbacks(gNotificationWork, FALSE);
        CloseThreadpoolWork(gNotificationWork);
    }
    Gdiplus::GdiplusShutdown(token);
    return result;
}
