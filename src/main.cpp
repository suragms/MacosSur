#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>

namespace {
constexpr wchar_t CLASS_NAME[] = L"MacosSur.ControlCenter";
constexpr wchar_t BAR_CLASS_NAME[] = L"MacosSur.MenuBar";
constexpr wchar_t DOCK_CLASS_NAME[] = L"MacosSur.Dock";
constexpr wchar_t LAUNCHER_CLASS_NAME[] = L"MacosSur.Launcher";
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT TRAY_ID = 1;
constexpr int WIDTH = 356;
constexpr int HEIGHT = 268;
constexpr int BAR_HEIGHT = 32;
constexpr int DOCK_WIDTH = 510;
constexpr int DOCK_HEIGHT = 78;
constexpr int LAUNCHER_WIDTH = 640;
constexpr int LAUNCHER_HEIGHT = 430;
struct Palette { COLORREF bg, card, hover, text, secondary, accent; BYTE opacity; };
constexpr Palette CLASSIC{ RGB(24, 26, 31), RGB(39, 42, 49), RGB(53, 57, 66), RGB(246, 247, 250), RGB(164, 170, 181), RGB(69, 145, 255), 255 };
constexpr Palette GLASS{ RGB(33, 43, 58), RGB(72, 86, 106), RGB(91, 108, 131), RGB(250, 252, 255), RGB(206, 216, 230), RGB(91, 165, 255), 232 };
constexpr Palette LIGHT{ RGB(237, 241, 247), RGB(255, 255, 255), RGB(222, 230, 240), RGB(29, 35, 45), RGB(99, 108, 121), RGB(42, 123, 238), 245 };
constexpr Palette MIDNIGHT{ RGB(14, 18, 27), RGB(27, 33, 45), RGB(40, 49, 66), RGB(239, 243, 250), RGB(153, 165, 184), RGB(117, 142, 255), 255 };

enum Action { None, TouchKeyboard, LockScreen };
enum DockAction { Finder, Browser, Notes, ControlCenter, Launchpad };
HWND g_window;
HWND g_bar, g_dock, g_launcher;
NOTIFYICONDATAW g_tray{};
Action g_hover = None;
int g_dockHover = -1;
int g_launcherHover = -1;
bool g_trackingMouse;
bool g_dockTrackingMouse;
bool g_glassTheme = true;
int g_themeIndex = 1;

const Palette& Colors() {
    switch (g_themeIndex) {
    case 0: return LIGHT;
    case 2: return CLASSIC;
    case 3: return MIDNIGHT;
    default: return GLASS;
    }
}

RECT ButtonRect(Action action) {
    return action == TouchKeyboard ? RECT{ 20, 86, WIDTH - 20, 158 } : RECT{ 20, 170, WIDTH - 20, 242 };
}

void Rounded(HDC dc, const RECT& r, int radius, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ old = SelectObject(dc, brush);
    HPEN pen = g_glassTheme ? CreatePen(PS_SOLID, 1, RGB(125, 149, 179)) : CreatePen(PS_NULL, 0, color);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
    SelectObject(dc, oldPen);
    SelectObject(dc, old);
    DeleteObject(pen);
    DeleteObject(brush);
}

void Label(HDC dc, const wchar_t* value, const RECT& r, int size, COLORREF color, int weight = FW_NORMAL) {
    HFONT font = CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, value, -1, const_cast<RECT*>(&r), DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS);
    SelectObject(dc, old);
    DeleteObject(font);
}

void CenterLabel(HDC dc, const wchar_t* value, const RECT& r, int size, COLORREF color, int weight = FW_NORMAL) {
    HFONT font = CreateFontW(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT); SetTextColor(dc, color);
    DrawTextW(dc, value, -1, const_cast<RECT*>(&r), DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
    SelectObject(dc, old); DeleteObject(font);
}

void DrawKeyboard(HDC dc, int x, int y) {
    RECT body{ x - 16, y - 11, x + 16, y + 11 };
    HPEN pen = CreatePen(PS_SOLID, 2, Colors().text);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(dc, body.left, body.top, body.right, body.bottom, 5, 5);
    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 5; ++col) {
            int kx = x - 10 + col * 5, ky = y - 5 + row * 7;
            MoveToEx(dc, kx, ky, nullptr); LineTo(dc, kx + 2, ky);
        }
    MoveToEx(dc, x - 6, y + 6, nullptr); LineTo(dc, x + 7, y + 6);
    SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
}

void DrawLock(HDC dc, int x, int y) {
    HPEN pen = CreatePen(PS_SOLID, 2, Colors().text);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(dc, x - 12, y - 1, x + 12, y + 15, 4, 4);
    Arc(dc, x - 8, y - 14, x + 8, y + 4, x - 8, y - 3, x + 8, y - 3);
    SelectObject(dc, oldBrush);
    HBRUSH dot = CreateSolidBrush(Colors().text);
    HGDIOBJ old = SelectObject(dc, dot);
    Ellipse(dc, x - 2, y + 4, x + 2, y + 8);
    SelectObject(dc, old); DeleteObject(dot);
    SelectObject(dc, oldPen); DeleteObject(pen);
}

void Paint(HDC target) {
    RECT client{ 0, 0, WIDTH, HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, WIDTH, HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg);
    FillRect(buffer, &client, bg);
    DeleteObject(bg);

    RECT header{ 22, 16, WIDTH - 22, 48 };
    Label(buffer, L"Control Center", header, 22, Colors().text, FW_SEMIBOLD);
    RECT caption{ 23, 48, WIDTH - 22, 72 };
    Label(buffer, L"Quick actions", caption, 13, Colors().secondary);

    for (Action action : { TouchKeyboard, LockScreen }) {
        RECT r = ButtonRect(action);
        Rounded(buffer, r, 16, g_hover == action ? Colors().hover : Colors().card);
        int cx = r.left + 31, cy = (r.top + r.bottom) / 2;
        HBRUSH accent = CreateSolidBrush(Colors().accent);
        RECT iconBg{ cx - 22, cy - 22, cx + 22, cy + 22 };
        HGDIOBJ old = SelectObject(buffer, accent);
        RoundRect(buffer, iconBg.left, iconBg.top, iconBg.right, iconBg.bottom, 14, 14);
        SelectObject(buffer, old); DeleteObject(accent);
        if (action == TouchKeyboard) DrawKeyboard(buffer, cx, cy);
        else DrawLock(buffer, cx, cy - 1);

        RECT title{ r.left + 66, r.top + 12, r.right - 14, r.top + 39 };
        RECT subtitle{ r.left + 66, r.top + 38, r.right - 14, r.top + 62 };
        Label(buffer, action == TouchKeyboard ? L"Touch Keyboard" : L"Lock Screen", title, 16, Colors().text, FW_SEMIBOLD);
        Label(buffer, action == TouchKeyboard ? L"Open the Windows touch keyboard" : L"Lock this Windows session", subtitle, 12, Colors().secondary);
    }

    RECT footer{ 22, HEIGHT - 23, WIDTH - 22, HEIGHT - 5 };
    Label(buffer, L"MacosSur  •  Windows quick actions", footer, 11, Colors().secondary);
    BitBlt(target, 0, 0, WIDTH, HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(buffer);
}

BYTE BatteryPercent() {
    SYSTEM_POWER_STATUS power{};
    return GetSystemPowerStatus(&power) && power.BatteryLifePercent <= 100 ? power.BatteryLifePercent : 255;
}

void DrawBattery(HDC dc, int x, int y) {
    BYTE percent = BatteryPercent();
    HPEN pen = CreatePen(PS_SOLID, 1, Colors().secondary);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(dc, x, y - 6, x + 24, y + 6, 3, 3);
    MoveToEx(dc, x + 26, y - 2, nullptr); LineTo(dc, x + 26, y + 2);
    SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
    if (percent <= 100) {
        RECT fill{ x + 2, y - 4, x + 2 + (20 * percent / 100), y + 4 };
        HBRUSH brush = CreateSolidBrush(percent <= 15 ? RGB(245, 82, 82) : Colors().accent);
        FillRect(dc, &fill, brush);
        DeleteObject(brush);
    }
}

void PaintBar(HDC target) {
    RECT client{}; GetClientRect(g_bar, &client);
    int width = client.right;
    if (width <= 0) return;
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, width, BAR_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg);
    FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT brand{ 18, 0, 160, BAR_HEIGHT };
    Label(buffer, L"MacosSur", brand, 14, Colors().text, FW_SEMIBOLD);
    BYTE percent = BatteryPercent();
    wchar_t status[24]{};
    if (percent <= 100) swprintf_s(status, L"%u%%", (unsigned)percent);
    else wcscpy_s(status, L"--%");
    SYSTEMTIME now{}; GetLocalTime(&now);
    wchar_t clockText[24]{}; swprintf_s(clockText, L"%02u:%02u", now.wHour, now.wMinute);
    RECT clock{ width - 256, 0, width - 176, BAR_HEIGHT };
    Label(buffer, clockText, clock, 12, Colors().text);
    int x = width - 150;
    DrawBattery(buffer, x, BAR_HEIGHT / 2);
    RECT batt{ x + 34, 0, width - 62, BAR_HEIGHT };
    Label(buffer, status, batt, 12, percent <= 15 ? RGB(255, 125, 125) : Colors().text, FW_MEDIUM);
    RECT cc{ width - 50, 5, width - 10, BAR_HEIGHT - 5 };
    Rounded(buffer, cc, 8, Colors().card);
    for (int row = 0; row < 2; ++row) for (int col = 0; col < 2; ++col) {
        RECT dot{ width - 38 + col * 8, 11 + row * 8, width - 34 + col * 8, 15 + row * 8 };
        HBRUSH brush = CreateSolidBrush(Colors().text);
        FillRect(buffer, &dot, brush); DeleteObject(brush);
    }
    HPEN edge = CreatePen(PS_SOLID, 1, RGB(95, 111, 132));
    HGDIOBJ oldPen = SelectObject(buffer, edge);
    MoveToEx(buffer, 0, BAR_HEIGHT - 1, nullptr); LineTo(buffer, width, BAR_HEIGHT - 1);
    SelectObject(buffer, oldPen); DeleteObject(edge);
    BitBlt(target, 0, 0, width, BAR_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

RECT DockButton(int index) {
    const int left = 30 + index * 92;
    return RECT{ left, 8, left + 56, 68 };
}

void OpenDockAction(int index);

void PaintDock(HDC target) {
    RECT client{}; GetClientRect(g_dock, &client);
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, DOCK_WIDTH, DOCK_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH clear = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(buffer, &client, clear); DeleteObject(clear);
    Rounded(buffer, RECT{ 4, 3, DOCK_WIDTH - 4, DOCK_HEIGHT - 3 }, 24, Colors().bg);
    const wchar_t* names[] = { L"Files", L"Web", L"Notes", L"Control", L"Apps" };
    const wchar_t* marks[] = { L"F", L"W", L"N", L"••", L"▦" };
    COLORREF accents[] = { RGB(88, 161, 245), RGB(97, 145, 239), RGB(243, 203, 90), Colors().accent, RGB(111, 190, 148) };
    for (int i = 0; i < 5; ++i) {
        RECT r = DockButton(i);
        if (g_dockHover == i) Rounded(buffer, RECT{ r.left - 3, r.top - 2, r.right + 3, r.bottom + 1 }, 12, Colors().hover);
        RECT icon{ r.left + 10, r.top + 1, r.right - 10, r.top + 34 };
        Rounded(buffer, icon, 9, accents[i]);
        RECT mark{ icon.left, icon.top, icon.right, icon.bottom };
        CenterLabel(buffer, marks[i], mark, i == 3 ? 10 : 18, Colors().text, FW_BOLD);
        RECT caption{ r.left - 6, r.top + 36, r.right + 6, r.bottom };
        CenterLabel(buffer, names[i], caption, 10, Colors().secondary);
    }
    BitBlt(target, 0, 0, DOCK_WIDTH, DOCK_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

Action HitTest(POINT point) {
    for (Action action : { TouchKeyboard, LockScreen }) {
        RECT r = ButtonRect(action);
        if (PtInRect(&r, point)) return action;
    }
    return None;
}

void OpenTouchKeyboard() {
    wchar_t common[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAM_FILES_COMMON, nullptr, SHGFP_TYPE_CURRENT, common))) {
        std::wstring path = std::wstring(common) + L"\\Microsoft Shared\\Ink\\TabTip.exe";
        if (GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES) {
            ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
    }
    ShellExecuteW(nullptr, L"open", L"TabTip.exe", nullptr, nullptr, SW_SHOWNORMAL);
}

void HidePanel() { ShowWindow(g_window, SW_HIDE); }

void ShowPanel() {
    POINT cursor{}; GetCursorPos(&cursor);
    HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{ sizeof(info) };
    GetMonitorInfoW(monitor, &info);
    int x = info.rcWork.right - WIDTH - 12;
    int y = info.rcWork.bottom - HEIGHT - 12;
    SetWindowPos(g_window, HWND_TOPMOST, x, y, WIDTH, HEIGHT, SWP_SHOWWINDOW);
    SetForegroundWindow(g_window);
}

void TogglePanel() {
    if (IsWindowVisible(g_window)) HidePanel();
    else ShowPanel();
}

void ShowTrayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"Open Control Center");
    HMENU themes = CreatePopupMenu();
    const wchar_t* themeNames[] = { L"Light", L"Glass", L"Dark", L"Midnight" };
    for (int i = 0; i < 4; ++i) AppendMenuW(themes, MF_STRING | (g_themeIndex == i ? MF_CHECKED : 0), 10 + i, themeNames[i]);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(themes), L"Appearance");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 2, L"Exit MacosSur");
    POINT point{}; GetCursorPos(&point);
    SetForegroundWindow(g_window);
    UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, g_window, nullptr);
    DestroyMenu(menu);
    if (command == 1) ShowPanel();
    else if (command >= 10 && command <= 13) {
        g_themeIndex = static_cast<int>(command - 10);
        g_glassTheme = g_themeIndex == 1;
        for (HWND hwnd : { g_window, g_bar, g_dock, g_launcher }) {
            if (hwnd) { SetLayeredWindowAttributes(hwnd, 0, Colors().opacity, LWA_ALPHA); InvalidateRect(hwnd, nullptr, FALSE); }
        }
    }
    else if (command == 2) DestroyWindow(g_window);
}

void OpenDockAction(int index) {
    if (index == Finder) ShellExecuteW(nullptr, L"open", L"explorer.exe", nullptr, nullptr, SW_SHOWNORMAL);
    else if (index == Browser) {
        HINSTANCE result = ShellExecuteW(nullptr, L"open", L"msedge.exe", nullptr, nullptr, SW_SHOWNORMAL);
        if ((INT_PTR)result <= 32) ShellExecuteW(nullptr, L"open", L"https://www.bing.com", nullptr, nullptr, SW_SHOWNORMAL);
    }
    else if (index == Notes) ShellExecuteW(nullptr, L"open", L"notepad.exe", nullptr, nullptr, SW_SHOWNORMAL);
    else if (index == ControlCenter) ShowPanel();
    else if (index == Launchpad) {
        if (!g_launcher || !IsWindow(g_launcher)) {
            HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
            MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
            int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - LAUNCHER_WIDTH) / 2;
            int y = info.rcMonitor.top + (info.rcMonitor.bottom - info.rcMonitor.top - LAUNCHER_HEIGHT) / 2;
            g_launcher = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, LAUNCHER_CLASS_NAME,
                L"MacosSur Apps", WS_POPUP, x, y, LAUNCHER_WIDTH, LAUNCHER_HEIGHT, nullptr, nullptr,
                GetModuleHandleW(nullptr), nullptr);
            if (g_launcher) SetWindowRgn(g_launcher, CreateRoundRectRgn(0, 0, LAUNCHER_WIDTH + 1, LAUNCHER_HEIGHT + 1, 24, 24), TRUE);
        }
        if (g_launcher) { SetLayeredWindowAttributes(g_launcher, 0, Colors().opacity, LWA_ALPHA); ShowWindow(g_launcher, SW_SHOWNORMAL); SetForegroundWindow(g_launcher); }
    }
}

struct LauncherApp { const wchar_t* name; const wchar_t* command; };
constexpr LauncherApp LAUNCHER_APPS[] = {
    { L"File Explorer", L"explorer.exe" }, { L"Microsoft Edge", L"msedge.exe" }, { L"Notepad", L"notepad.exe" },
    { L"Calculator", L"calc.exe" }, { L"Settings", L"ms-settings:" }, { L"Paint", L"mspaint.exe" },
    { L"Task View", nullptr }, { L"Touch Keyboard", L"TabTip.exe" }, { L"Control Center", nullptr },
    { L"Search", nullptr }, { L"Widgets", L"ms-widgets:" }, { L"Voice Typing", nullptr }
};

RECT LauncherAppRect(int index) {
    const int col = index % 3, row = index / 3;
    const int x = 28 + col * 194, y = 104 + row * 75;
    return RECT{ x, y, x + 172, y + 62 };
}

void PaintLauncher(HDC target) {
    RECT client{ 0, 0, LAUNCHER_WIDTH, LAUNCHER_HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, LAUNCHER_WIDTH, LAUNCHER_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT heading{ 30, 22, LAUNCHER_WIDTH - 30, 58 };
    Label(buffer, L"Applications", heading, 24, Colors().text, FW_SEMIBOLD);
    RECT help{ 32, 61, LAUNCHER_WIDTH - 30, 88 };
    Label(buffer, L"Launch Windows apps from MacosSur", help, 13, Colors().secondary);
    for (int i = 0; i < 12; ++i) {
        RECT r = LauncherAppRect(i); Rounded(buffer, r, 14, g_launcherHover == i ? Colors().hover : Colors().card);
        RECT icon{ r.left + 10, r.top + 11, r.left + 50, r.top + 51 };
        COLORREF color = i == 8 ? Colors().accent : RGB(88 + (i * 13) % 100, 130 + (i * 11) % 80, 205);
        Rounded(buffer, icon, 12, color);
        wchar_t initial[2]{ LAUNCHER_APPS[i].name[0], 0 };
        CenterLabel(buffer, initial, icon, 20, Colors().text, FW_BOLD);
        RECT label{ r.left + 58, r.top + 3, r.right - 4, r.bottom - 3 };
        Label(buffer, LAUNCHER_APPS[i].name, label, 12, Colors().text, FW_SEMIBOLD);
    }
    RECT footer{ 30, LAUNCHER_HEIGHT - 31, LAUNCHER_WIDTH - 20, LAUNCHER_HEIGHT - 8 };
    Label(buffer, L"MacosSur app launcher  •  Esc to close", footer, 11, Colors().secondary);
    BitBlt(target, 0, 0, LAUNCHER_WIDTH, LAUNCHER_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

LRESULT CALLBACK LauncherProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_MOUSEMOVE: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) }; int hover = -1;
        for (int i = 0; i < 12; ++i) { RECT r = LauncherAppRect(i); if (PtInRect(&r, point)) hover = i; }
        if (hover != g_launcherHover) { g_launcherHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        for (int i = 0; i < 12; ++i) { RECT r = LauncherAppRect(i); if (!PtInRect(&r, point)) continue;
            if (i == 8) ShowPanel();
            else if (i == 6 || i == 9 || i == 11) {
                WORD key = i == 6 ? VK_TAB : i == 9 ? 'S' : 'H';
                INPUT keys[4]{};
                keys[0].type = INPUT_KEYBOARD; keys[0].ki.wVk = VK_LWIN;
                keys[1].type = INPUT_KEYBOARD; keys[1].ki.wVk = key;
                keys[2].type = INPUT_KEYBOARD; keys[2].ki.wVk = key; keys[2].ki.dwFlags = KEYEVENTF_KEYUP;
                keys[3].type = INPUT_KEYBOARD; keys[3].ki.wVk = VK_LWIN; keys[3].ki.dwFlags = KEYEVENTF_KEYUP;
                SendInput(4, keys, sizeof(INPUT));
            }
            else ShellExecuteW(nullptr, L"open", LAUNCHER_APPS[i].command, nullptr, nullptr, SW_SHOWNORMAL);
            ShowWindow(window, SW_HIDE); break;
        }
        return 0;
    }
    case WM_KEYDOWN: if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE); return 0;
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintLauncher(dc); EndPaint(window, &ps); return 0; }
    case WM_ACTIVATE: if (LOWORD(wParam) == WA_INACTIVE) ShowWindow(window, SW_HIDE); return 0;
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY: g_launcher = nullptr; return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK BarProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: SetTimer(window, 1, 30000, nullptr); return 0;
    case WM_TIMER: InvalidateRect(window, nullptr, FALSE); return 0;
    case WM_POWERBROADCAST:
        if (wParam == PBT_APMPOWERSTATUSCHANGE || wParam == PBT_POWERSETTINGCHANGE) InvalidateRect(window, nullptr, FALSE);
        return TRUE;
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        RECT client{}; GetClientRect(window, &client);
        if (point.x >= client.right - 56) ShowPanel();
        else if (point.x < 170) OpenDockAction(Launchpad);
        else if (point.x >= client.right - 256 && point.x < client.right - 176)
            ShellExecuteW(nullptr, L"open", L"ms-actioncenter:", nullptr, nullptr, SW_SHOWNORMAL);
        return 0;
    }
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintBar(dc); EndPaint(window, &ps); return 0; }
    case WM_DESTROY: KillTimer(window, 1); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK DockProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_MOUSEMOVE: {
        if (!g_dockTrackingMouse) {
            TRACKMOUSEEVENT event{ sizeof(event), TME_LEAVE, window, 0 };
            TrackMouseEvent(&event); g_dockTrackingMouse = true;
        }
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hover = -1;
        for (int i = 0; i < 5; ++i) { RECT button = DockButton(i); if (PtInRect(&button, point)) hover = i; }
        if (hover != g_dockHover) { g_dockHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSELEAVE: g_dockTrackingMouse = false; g_dockHover = -1; InvalidateRect(window, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        for (int i = 0; i < 5; ++i) { RECT button = DockButton(i); if (PtInRect(&button, point)) { OpenDockAction(i); break; } }
        return 0;
    }
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintDock(dc); EndPaint(window, &ps); return 0; }
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        SetLayeredWindowAttributes(window, 0, Colors().opacity, LWA_ALPHA);
        g_tray.cbSize = sizeof(g_tray);
        g_tray.hWnd = window;
        g_tray.uID = TRAY_ID;
        g_tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        g_tray.uCallbackMessage = WM_TRAY;
        g_tray.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wcscpy_s(g_tray.szTip, L"MacosSur Control Center");
        Shell_NotifyIconW(NIM_ADD, &g_tray);
        g_tray.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &g_tray);
        return 0;
    case WM_TRAY:
        if (LOWORD(lParam) == WM_LBUTTONUP || LOWORD(lParam) == WM_LBUTTONDBLCLK) TogglePanel();
        else if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) ShowTrayMenu();
        return 0;
    case WM_MOUSEMOVE: {
        if (!g_trackingMouse) {
            TRACKMOUSEEVENT event{ sizeof(event), TME_LEAVE, window, 0 };
            TrackMouseEvent(&event); g_trackingMouse = true;
        }
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        Action hover = HitTest(point);
        if (hover != g_hover) { g_hover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSELEAVE:
        g_trackingMouse = false; g_hover = None; InvalidateRect(window, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        Action action = HitTest(point);
        if (action == TouchKeyboard) { HidePanel(); OpenTouchKeyboard(); }
        else if (action == LockScreen) { HidePanel(); LockWorkStation(); }
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) HidePanel();
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) HidePanel();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); Paint(dc); EndPaint(window, &ps); return 0;
    }
    case WM_CLOSE:
        HidePanel(); return 0;
    case WM_DESTROY:
        if (g_bar) { DestroyWindow(g_bar); g_bar = nullptr; }
        if (g_dock) { DestroyWindow(g_dock); g_dock = nullptr; }
        Shell_NotifyIconW(NIM_DELETE, &g_tray);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = CLASS_NAME;
    if (!RegisterClassExW(&wc)) return 1;

    WNDCLASSEXW barClass{ sizeof(barClass) };
    barClass.lpfnWndProc = BarProc; barClass.hInstance = instance; barClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); barClass.lpszClassName = BAR_CLASS_NAME;
    if (!RegisterClassExW(&barClass)) return 3;
    WNDCLASSEXW dockClass{ sizeof(dockClass) };
    dockClass.lpfnWndProc = DockProc; dockClass.hInstance = instance; dockClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); dockClass.lpszClassName = DOCK_CLASS_NAME;
    if (!RegisterClassExW(&dockClass)) return 4;
    WNDCLASSEXW launcherClass{ sizeof(launcherClass) };
    launcherClass.lpfnWndProc = LauncherProc; launcherClass.hInstance = instance; launcherClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); launcherClass.lpszClassName = LAUNCHER_CLASS_NAME;
    if (!RegisterClassExW(&launcherClass)) return 7;

    g_window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, CLASS_NAME, L"MacosSur Control Center",
        WS_POPUP, 0, 0, WIDTH, HEIGHT, nullptr, nullptr, instance, nullptr);
    if (!g_window) return 2;
    SetWindowRgn(g_window, CreateRoundRectRgn(0, 0, WIDTH + 1, HEIGHT + 1, 22, 22), TRUE);

    HMONITOR primary = MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(primary, &info);
    int barWidth = info.rcMonitor.right - info.rcMonitor.left;
    g_bar = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        BAR_CLASS_NAME, L"MacosSur Menu Bar", WS_POPUP, info.rcMonitor.left, info.rcMonitor.top, barWidth, BAR_HEIGHT,
        nullptr, nullptr, instance, nullptr);
    if (!g_bar) { DestroyWindow(g_window); return 5; }
    SetLayeredWindowAttributes(g_bar, 0, Colors().opacity, LWA_ALPHA);
    ShowWindow(g_bar, SW_SHOWNOACTIVATE);
    int dockX = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - DOCK_WIDTH) / 2;
    int dockY = info.rcWork.bottom - DOCK_HEIGHT - 8;
    g_dock = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        DOCK_CLASS_NAME, L"MacosSur Dock", WS_POPUP, dockX, dockY, DOCK_WIDTH, DOCK_HEIGHT,
        nullptr, nullptr, instance, nullptr);
    if (!g_dock) { DestroyWindow(g_window); return 6; }
    SetWindowRgn(g_dock, CreateRoundRectRgn(0, 0, DOCK_WIDTH + 1, DOCK_HEIGHT + 1, 26, 26), TRUE);
    SetLayeredWindowAttributes(g_dock, 0, Colors().opacity, LWA_ALPHA);
    ShowWindow(g_dock, SW_SHOWNOACTIVATE);
    ShowPanel();

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
