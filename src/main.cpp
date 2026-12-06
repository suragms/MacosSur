#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>

namespace {
constexpr wchar_t CLASS_NAME[] = L"MacosSur.ControlCenter";
constexpr wchar_t BAR_CLASS_NAME[] = L"MacosSur.MenuBar";
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT TRAY_ID = 1;
constexpr int WIDTH = 356;
constexpr int HEIGHT = 268;
constexpr int BAR_HEIGHT = 34;
constexpr COLORREF BG = RGB(24, 26, 31);
constexpr COLORREF CARD = RGB(39, 42, 49);
constexpr COLORREF CARD_HOVER = RGB(53, 57, 66);
constexpr COLORREF TEXT = RGB(246, 247, 250);
constexpr COLORREF SECONDARY = RGB(164, 170, 181);
constexpr COLORREF ACCENT = RGB(69, 145, 255);

enum Action { None, TouchKeyboard, LockScreen };
HWND g_window;
HWND g_bar;
NOTIFYICONDATAW g_tray{};
Action g_hover = None;
bool g_trackingMouse;

RECT ButtonRect(Action action) {
    return action == TouchKeyboard ? RECT{ 20, 86, WIDTH - 20, 158 } : RECT{ 20, 170, WIDTH - 20, 242 };
}

void Rounded(HDC dc, const RECT& r, int radius, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    HGDIOBJ old = SelectObject(dc, brush);
    HPEN pen = CreatePen(PS_NULL, 0, color);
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

void DrawKeyboard(HDC dc, int x, int y) {
    RECT body{ x - 16, y - 11, x + 16, y + 11 };
    HPEN pen = CreatePen(PS_SOLID, 2, TEXT);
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
    HPEN pen = CreatePen(PS_SOLID, 2, TEXT);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(dc, x - 12, y - 1, x + 12, y + 15, 4, 4);
    Arc(dc, x - 8, y - 14, x + 8, y + 4, x - 8, y - 3, x + 8, y - 3);
    SelectObject(dc, oldBrush);
    HBRUSH dot = CreateSolidBrush(TEXT);
    HGDIOBJ old = SelectObject(dc, dot);
    Ellipse(dc, x - 2, y + 4, x + 2, y + 8);
    SelectObject(dc, old); DeleteObject(dot);
    SelectObject(dc, oldPen); DeleteObject(pen);
}

BYTE BatteryPercent() {
    SYSTEM_POWER_STATUS power{};
    return GetSystemPowerStatus(&power) && power.BatteryLifePercent <= 100 ? power.BatteryLifePercent : 255;
}

void DrawBattery(HDC dc, int x, int y, BYTE percent) {
    RECT body{ x, y - 7, x + 25, y + 7 };
    HPEN outline = CreatePen(PS_SOLID, 1, SECONDARY);
    HGDIOBJ oldPen = SelectObject(dc, outline);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    RoundRect(dc, body.left, body.top, body.right, body.bottom, 3, 3);
    MoveToEx(dc, body.right + 2, y - 3, nullptr); LineTo(dc, body.right + 2, y + 3);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(outline);
    if (percent <= 100) {
        int fillWidth = (21 * percent) / 100;
        RECT fill{ x + 2, y - 5, x + 2 + fillWidth, y + 5 };
        HBRUSH brush = CreateSolidBrush(percent <= 15 ? RGB(245, 82, 82) : ACCENT);
        FillRect(dc, &fill, brush);
        DeleteObject(brush);
    }
}

void PaintBar(HDC target) {
    RECT client{};
    GetClientRect(g_bar, &client);
    int width = client.right - client.left;
    if (width <= 0) return;
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, width, BAR_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(BG);
    FillRect(buffer, &client, bg);
    DeleteObject(bg);

    RECT brand{ 18, 0, 160, BAR_HEIGHT };
    Label(buffer, L"MacosSur", brand, 14, TEXT, FW_SEMIBOLD);

    BYTE percent = BatteryPercent();
    int batteryX = width - 150;
    DrawBattery(buffer, batteryX, BAR_HEIGHT / 2, percent);
    wchar_t batteryText[24]{};
    if (percent <= 100) swprintf_s(batteryText, L"%u%%", (unsigned)percent);
    else wcscpy_s(batteryText, L"--%");
    RECT batteryLabel{ batteryX + 34, 0, width - 76, BAR_HEIGHT };
    HFONT font = CreateFontW(-12, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
    HGDIOBJ oldFont = SelectObject(buffer, font);
    SetBkMode(buffer, TRANSPARENT);
    SetTextColor(buffer, percent <= 100 && percent <= 15 ? RGB(255, 115, 115) : TEXT);
    DrawTextW(buffer, batteryText, -1, &batteryLabel, DT_SINGLELINE | DT_VCENTER | DT_LEFT);
    SelectObject(buffer, oldFont);
    DeleteObject(font);

    RECT control{ width - 56, 5, width - 12, BAR_HEIGHT - 5 };
    Rounded(buffer, control, 8, CARD);
    for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 2; ++col) {
            int cx = width - 41 + col * 8, cy = 12 + row * 8;
            RECT dot{ cx, cy, cx + 4, cy + 4 };
            HBRUSH dotBrush = CreateSolidBrush(TEXT);
            FillRect(buffer, &dot, dotBrush);
            DeleteObject(dotBrush);
        }
    HPEN divider = CreatePen(PS_SOLID, 1, RGB(58, 61, 69));
    HGDIOBJ oldPen = SelectObject(buffer, divider);
    MoveToEx(buffer, 0, BAR_HEIGHT - 1, nullptr); LineTo(buffer, width, BAR_HEIGHT - 1);
    SelectObject(buffer, oldPen); DeleteObject(divider);

    BitBlt(target, 0, 0, width, BAR_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(buffer);
}

void Paint(HDC target) {
    RECT client{ 0, 0, WIDTH, HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, WIDTH, HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(BG);
    FillRect(buffer, &client, bg);
    DeleteObject(bg);

    RECT header{ 22, 16, WIDTH - 22, 48 };
    Label(buffer, L"Control Center", header, 22, TEXT, FW_SEMIBOLD);
    RECT caption{ 23, 48, WIDTH - 22, 72 };
    Label(buffer, L"Quick actions", caption, 13, SECONDARY);

    for (Action action : { TouchKeyboard, LockScreen }) {
        RECT r = ButtonRect(action);
        Rounded(buffer, r, 16, g_hover == action ? CARD_HOVER : CARD);
        int cx = r.left + 31, cy = (r.top + r.bottom) / 2;
        HBRUSH accent = CreateSolidBrush(ACCENT);
        RECT iconBg{ cx - 22, cy - 22, cx + 22, cy + 22 };
        HGDIOBJ old = SelectObject(buffer, accent);
        RoundRect(buffer, iconBg.left, iconBg.top, iconBg.right, iconBg.bottom, 14, 14);
        SelectObject(buffer, old); DeleteObject(accent);
        if (action == TouchKeyboard) DrawKeyboard(buffer, cx, cy);
        else DrawLock(buffer, cx, cy - 1);

        RECT title{ r.left + 66, r.top + 12, r.right - 14, r.top + 39 };
        RECT subtitle{ r.left + 66, r.top + 38, r.right - 14, r.top + 62 };
        Label(buffer, action == TouchKeyboard ? L"Touch Keyboard" : L"Lock Screen", title, 16, TEXT, FW_SEMIBOLD);
        Label(buffer, action == TouchKeyboard ? L"Open the Windows touch keyboard" : L"Lock this Windows session", subtitle, 12, SECONDARY);
    }

    RECT footer{ 22, HEIGHT - 23, WIDTH - 22, HEIGHT - 5 };
    Label(buffer, L"MacosSur  •  Windows quick actions", footer, 11, SECONDARY);
    BitBlt(target, 0, 0, WIDTH, HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(buffer);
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
    HMONITOR monitor = g_bar ? MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY) : MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{ sizeof(info) };
    GetMonitorInfoW(monitor, &info);
    int x = info.rcMonitor.right - WIDTH - 12;
    int y = info.rcMonitor.top + BAR_HEIGHT + 6;
    if (y + HEIGHT > info.rcWork.bottom - 8) y = info.rcWork.bottom - HEIGHT - 8;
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
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 2, L"Exit MacosSur");
    POINT point{}; GetCursorPos(&point);
    SetForegroundWindow(g_window);
    UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, g_window, nullptr);
    DestroyMenu(menu);
    if (command == 1) ShowPanel();
    else if (command == 2) DestroyWindow(g_window);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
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
        Shell_NotifyIconW(NIM_DELETE, &g_tray);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK BarProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        SetTimer(window, 1, 30000, nullptr);
        return 0;
    case WM_TIMER:
        InvalidateRect(window, nullptr, FALSE);
        return 0;
    case WM_POWERBROADCAST:
        if (wParam == PBT_APMPOWERSTATUSCHANGE || wParam == PBT_POWERSETTINGCHANGE) InvalidateRect(window, nullptr, FALSE);
        return TRUE;
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        RECT client{}; GetClientRect(window, &client);
        if (point.x >= client.right - 60) ShowPanel();
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintBar(dc); EndPaint(window, &ps); return 0;
    }
    case WM_DESTROY:
        KillTimer(window, 1); return 0;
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
    barClass.lpfnWndProc = BarProc;
    barClass.hInstance = instance;
    barClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    barClass.lpszClassName = BAR_CLASS_NAME;
    if (!RegisterClassExW(&barClass)) return 3;

    g_window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, CLASS_NAME, L"MacosSur Control Center",
        WS_POPUP, 0, 0, WIDTH, HEIGHT, nullptr, nullptr, instance, nullptr);
    if (!g_window) return 2;
    SetWindowRgn(g_window, CreateRoundRectRgn(0, 0, WIDTH + 1, HEIGHT + 1, 22, 22), TRUE);

    HMONITOR primary = MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitorInfo{ sizeof(monitorInfo) };
    GetMonitorInfoW(primary, &monitorInfo);
    int barWidth = monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left;
    g_bar = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        BAR_CLASS_NAME, L"MacosSur Menu Bar", WS_POPUP,
        monitorInfo.rcMonitor.left, monitorInfo.rcMonitor.top, barWidth, BAR_HEIGHT,
        nullptr, nullptr, instance, nullptr);
    if (!g_bar) { DestroyWindow(g_window); return 4; }
    SetLayeredWindowAttributes(g_bar, 0, 242, LWA_ALPHA);
    ShowWindow(g_bar, SW_SHOWNOACTIVATE);
    ShowPanel();

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
