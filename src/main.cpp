#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <algorithm>
#include <cwctype>
#include <cstring>
#include <vector>
#include <string>

namespace {
constexpr wchar_t CLASS_NAME[] = L"MacosSur.ControlCenter";
constexpr wchar_t BAR_CLASS_NAME[] = L"MacosSur.MenuBar";
constexpr wchar_t DOCK_CLASS_NAME[] = L"MacosSur.Dock";
constexpr wchar_t LAUNCHER_CLASS_NAME[] = L"MacosSur.Launcher";
constexpr wchar_t SEARCH_CLASS_NAME[] = L"MacosSur.Spotlight";
constexpr wchar_t PREVIEW_CLASS_NAME[] = L"MacosSur.QuickLook";
constexpr wchar_t STAGE_CLASS_NAME[] = L"MacosSur.StageManager";
constexpr wchar_t FINDER_CLASS_NAME[] = L"MacosSur.Finder";
constexpr wchar_t FORCEQUIT_CLASS_NAME[] = L"MacosSur.ForceQuit";
constexpr wchar_t ACTIVITY_CLASS_NAME[] = L"MacosSur.ActivityMonitor";
constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT TRAY_ID = 1;
constexpr UINT HOTKEY_SPOTLIGHT = 0x4D53;
constexpr UINT HOTKEY_LAUNCHPAD = 0x4D54;
constexpr int WIDTH = 356;
constexpr int HEIGHT = 540;
constexpr int BAR_HEIGHT = 32;
constexpr int DOCK_WIDTH = 690;
constexpr int DOCK_HEIGHT = 78;
constexpr int DOCK_VERTICAL_WIDTH = 86;
constexpr int DOCK_VERTICAL_HEIGHT = 480;
constexpr int LAUNCHER_WIDTH = 640;
constexpr int LAUNCHER_HEIGHT = 580;
constexpr int LAUNCHER_COLUMNS = 3;
constexpr int LAUNCHER_VISIBLE_ROWS = 6;
constexpr int SEARCH_WIDTH = 620;
constexpr int SEARCH_HEIGHT = 128;
constexpr int PREVIEW_WIDTH = 760;
constexpr int PREVIEW_HEIGHT = 560;
constexpr int STAGE_WIDTH = 360;
constexpr int STAGE_HEIGHT = 600;
constexpr int FORCEQUIT_WIDTH = 520;
constexpr int FORCEQUIT_HEIGHT = 560;
constexpr int ACTIVITY_WIDTH = 700;
constexpr int ACTIVITY_HEIGHT = 600;
constexpr int FINDER_WIDTH = 940;
constexpr int FINDER_HEIGHT = 640;
constexpr int APP_MENU_MAX = 8;
constexpr int MAX_STAGE_ITEMS = 9;
struct Palette { COLORREF bg, card, hover, text, secondary, accent; BYTE opacity; };
constexpr Palette CLASSIC{ RGB(24, 26, 31), RGB(39, 42, 49), RGB(53, 57, 66), RGB(246, 247, 250), RGB(164, 170, 181), RGB(69, 145, 255), 255 };
constexpr Palette GLASS{ RGB(33, 43, 58), RGB(72, 86, 106), RGB(91, 108, 131), RGB(250, 252, 255), RGB(206, 216, 230), RGB(91, 165, 255), 232 };
constexpr Palette LIGHT{ RGB(237, 241, 247), RGB(255, 255, 255), RGB(222, 230, 240), RGB(29, 35, 45), RGB(99, 108, 121), RGB(42, 123, 238), 245 };
constexpr Palette MIDNIGHT{ RGB(14, 18, 27), RGB(27, 33, 45), RGB(40, 49, 66), RGB(239, 243, 250), RGB(153, 165, 184), RGB(117, 142, 255), 255 };
constexpr Palette WACOS{ RGB(229, 234, 242), RGB(246, 248, 252), RGB(214, 223, 236), RGB(30, 36, 46), RGB(93, 103, 119), RGB(0, 122, 255), 224 };

enum Action { None, TouchKeyboard, LockScreen, Network, Bluetooth, Display, Sound, LockScreenSettings };
enum DockAction { Finder, Browser, Notes, ControlCenter, Launchpad, Downloads, Trash };
HWND g_window;
HWND g_bar, g_dock, g_launcher, g_searchWindow, g_searchEdit, g_searchHint, g_previewWindow, g_stageWindow, g_finderWindow, g_finderAddress;
HWND g_forceQuitWindow;
HWND g_activityWindow;
HWND g_activeApp;
HWINEVENTHOOK g_foregroundHook;
RECT g_appMenuRects[APP_MENU_MAX]{};
int g_appMenuPositions[APP_MENU_MAX]{};
int g_appMenuCount;
WNDPROC g_searchEditOriginalProc;
WNDPROC g_finderEditOriginalProc;
HBRUSH g_searchEditBrush;
HBRUSH g_finderEditBrush;
ULONG_PTR g_gdiplusToken;
Gdiplus::Image* g_previewImage;
std::wstring g_previewPath;
std::wstring g_previewText;
NOTIFYICONDATAW g_tray{};
Action g_hover = None;
int g_dockHover = -1;
int g_dockPosition = 0;
int g_launcherHover = -1;
int g_launcherScroll = 0;
bool g_trackingMouse;
bool g_dockTrackingMouse;
bool g_glassTheme = true;
bool g_hotCorners = false;
bool g_cornerTriggered = false;
bool g_windowTitleTheme = false;
bool g_clipboardHistoryEnabled = false;
bool g_startOnLogin = false;
bool g_dockAutoHide = false;
int g_activeCorner = -1;
int g_themeIndex = 1;
struct WindowTitleState { HWND hwnd; DWORD processId; BOOL dark; COLORREF caption, text; bool hasDark, hasCaption, hasText; };
std::vector<WindowTitleState> g_originalWindowTitleStates;
std::vector<std::wstring> g_clipboardHistory;
std::wstring g_configPath;
struct StageEntry { HWND hwnd; std::wstring title, app; };
std::vector<StageEntry> g_stageEntries;
int g_stageHover = -1;
struct ForceQuitEntry { HWND hwnd; DWORD processId; std::wstring processName, title; };
std::vector<ForceQuitEntry> g_forceQuitEntries;
int g_forceQuitSelected = -1;
int g_forceQuitScroll = 0;
int g_forceQuitHover = -1;
struct ActivityEntry { DWORD processId; std::wstring name; double cpu; SIZE_T workingSet; };
struct ActivityCpuSample { DWORD processId; ULONGLONG processorTime; };
std::vector<ActivityEntry> g_activityEntries;
std::vector<ActivityCpuSample> g_activitySamples;
ULONGLONG g_activitySystemTime = 0;
int g_activityScroll = 0;
struct FinderEntry { std::wstring name, path; bool directory; ULONGLONG size; FILETIME modified; };
std::vector<FinderEntry> g_finderEntries;
std::vector<std::wstring> g_finderHistory;
int g_finderHistoryIndex = -1;
std::wstring g_finderPath;
int g_finderScroll = 0;
int g_finderSelected = -1;
int g_finderHover = -1;
bool g_finderRenaming = false;
int g_finderSortColumn = 0;
bool g_finderSortAscending = true;

const Palette& Colors() {
    switch (g_themeIndex) {
    case 0: return LIGHT;
    case 2: return CLASSIC;
    case 3: return MIDNIGHT;
    case 4: return WACOS;
    default: return GLASS;
    }
}

std::wstring CurrentExecutableCommand() {
    wchar_t path[MAX_PATH]{};
    DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (!length || length >= MAX_PATH) return L"";
    return std::wstring(L"\"") + path + L"\"";
}

bool IsAutoStartEnabled() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    wchar_t value[MAX_PATH + 2]{}; DWORD type = 0, bytes = sizeof(value);
    const LONG result = RegQueryValueExW(key, L"MacosSur", nullptr, &type, reinterpret_cast<BYTE*>(value), &bytes);
    RegCloseKey(key);
    return result == ERROR_SUCCESS && type == REG_SZ && _wcsicmp(value, CurrentExecutableCommand().c_str()) == 0;
}

bool SetAutoStartEnabled(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return false;
    LONG result = ERROR_SUCCESS;
    if (enabled) {
        const std::wstring command = CurrentExecutableCommand();
        if (command.empty()) { RegCloseKey(key); return false; }
        result = RegSetValueExW(key, L"MacosSur", 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
    }
    else {
        result = RegDeleteValueW(key, L"MacosSur");
        if (result == ERROR_FILE_NOT_FOUND) result = ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return result == ERROR_SUCCESS;
}

void LoadPreferences() {
    wchar_t localAppData[MAX_PATH]{};
    if (FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, localAppData))) return;
    std::wstring folder = std::wstring(localAppData) + L"\\MacosSur";
    CreateDirectoryW(folder.c_str(), nullptr);
    g_configPath = folder + L"\\settings.ini";
    g_themeIndex = static_cast<int>(GetPrivateProfileIntW(L"Appearance", L"Theme", 1, g_configPath.c_str()));
    if (g_themeIndex < 0 || g_themeIndex > 4) g_themeIndex = 1;
    g_glassTheme = g_themeIndex == 1 || g_themeIndex == 4;
    g_dockPosition = static_cast<int>(GetPrivateProfileIntW(L"Dock", L"Position", 0, g_configPath.c_str()));
    if (g_dockPosition < 0 || g_dockPosition > 2) g_dockPosition = 0;
    g_dockAutoHide = GetPrivateProfileIntW(L"Dock", L"AutoHide", 0, g_configPath.c_str()) != 0;
    g_hotCorners = GetPrivateProfileIntW(L"Desktop", L"HotCorners", 0, g_configPath.c_str()) != 0;
    g_windowTitleTheme = GetPrivateProfileIntW(L"Desktop", L"WindowTitleTheme", 0, g_configPath.c_str()) != 0;
    g_startOnLogin = IsAutoStartEnabled();
    g_finderSortColumn = static_cast<int>(GetPrivateProfileIntW(L"Finder", L"SortColumn", 0, g_configPath.c_str()));
    if (g_finderSortColumn < 0 || g_finderSortColumn > 2) g_finderSortColumn = 0;
    g_finderSortAscending = GetPrivateProfileIntW(L"Finder", L"SortAscending", 1, g_configPath.c_str()) != 0;
}

void SavePreference(const wchar_t* section, const wchar_t* key, int value) {
    if (g_configPath.empty()) return;
    wchar_t text[16]{}; swprintf_s(text, L"%d", value);
    WritePrivateProfileStringW(section, key, text, g_configPath.c_str());
}

RECT ButtonRect(Action action) {
    const int row = static_cast<int>(action) - static_cast<int>(TouchKeyboard);
    const int top = 84 + row * 60;
    return RECT{ 20, top, WIDTH - 20, top + 56 };
}

const wchar_t* ActionTitle(Action action) {
    switch (action) {
    case TouchKeyboard: return L"Touch Keyboard";
    case LockScreen: return L"Lock Screen";
    case LockScreenSettings: return L"Lock Screen appearance";
    case Network: return L"Wi-Fi and network settings";
    case Bluetooth: return L"Bluetooth settings";
    case Display: return L"Display settings";
    case Sound: return L"Sound settings";
    default: return L"";
    }
}

const wchar_t* ActionSubtitle(Action action) {
    switch (action) {
    case TouchKeyboard: return L"Open the Windows touch keyboard";
    case LockScreen: return L"Lock this Windows session";
    case LockScreenSettings: return L"Customize the secure Windows lock screen";
    case Network: return L"Manage Wi-Fi and network connections";
    case Bluetooth: return L"Connect or manage Bluetooth devices";
    case Display: return L"Resolution, brightness, and displays";
    case Sound: return L"Output devices, input, and volume";
    default: return L"";
    }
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

void DrawQuickIcon(HDC dc, Action action, int x, int y) {
    if (action == TouchKeyboard) { DrawKeyboard(dc, x, y); return; }
    if (action == LockScreen) { DrawLock(dc, x, y - 1); return; }
    HPEN pen = CreatePen(PS_SOLID, 2, Colors().text);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    if (action == Network) {
        Arc(dc, x - 12, y - 9, x + 12, y + 15, x - 12, y + 15, x + 12, y + 15);
        Arc(dc, x - 7, y - 4, x + 7, y + 10, x - 7, y + 10, x + 7, y + 10);
        SelectObject(dc, GetStockObject(DC_BRUSH)); SetDCBrushColor(dc, Colors().text);
        Ellipse(dc, x - 2, y + 7, x + 2, y + 11);
    }
    else if (action == Bluetooth) {
        MoveToEx(dc, x, y - 13, nullptr); LineTo(dc, x, y + 13);
        MoveToEx(dc, x, y - 13, nullptr); LineTo(dc, x + 9, y - 5); LineTo(dc, x - 8, y + 7);
        MoveToEx(dc, x, y + 13, nullptr); LineTo(dc, x + 9, y + 5); LineTo(dc, x - 8, y - 7);
    }
    else if (action == Display) {
        RoundRect(dc, x - 14, y - 10, x + 14, y + 8, 3, 3);
        MoveToEx(dc, x, y + 8, nullptr); LineTo(dc, x, y + 13);
        MoveToEx(dc, x - 7, y + 13, nullptr); LineTo(dc, x + 7, y + 13);
    }
    else if (action == Sound) {
        POINT speaker[] = { {x - 13,y - 5},{x - 7,y - 5},{x + 1,y - 12},{x + 1,y + 12},{x - 7,y + 5},{x - 13,y + 5} };
        Polygon(dc, speaker, 6);
        Arc(dc, x - 5, y - 11, x + 15, y + 11, x + 3, y - 11, x + 3, y + 11);
    }
    else if (action == LockScreenSettings) {
        RoundRect(dc, x - 13, y - 12, x + 13, y + 12, 4, 4);
        Ellipse(dc, x + 3, y - 8, x + 8, y - 3);
        MoveToEx(dc, x - 10, y + 8, nullptr); LineTo(dc, x - 4, y + 1); LineTo(dc, x + 1, y + 6); LineTo(dc, x + 5, y + 2); LineTo(dc, x + 10, y + 8);
    }
    SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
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
    Label(buffer, L"Quick actions and system settings", caption, 13, Colors().secondary);

    for (Action action : { TouchKeyboard, LockScreen, Network, Bluetooth, Display, Sound, LockScreenSettings }) {
        RECT r = ButtonRect(action);
        Rounded(buffer, r, 16, g_hover == action ? Colors().hover : Colors().card);
        int cx = r.left + 31, cy = (r.top + r.bottom) / 2;
        HBRUSH accent = CreateSolidBrush(Colors().accent);
        RECT iconBg{ cx - 22, cy - 22, cx + 22, cy + 22 };
        HGDIOBJ old = SelectObject(buffer, accent);
        RoundRect(buffer, iconBg.left, iconBg.top, iconBg.right, iconBg.bottom, 14, 14);
        SelectObject(buffer, old); DeleteObject(accent);
        DrawQuickIcon(buffer, action, cx, cy);

        RECT title{ r.left + 66, r.top + 4, r.right - 14, r.top + 29 };
        RECT subtitle{ r.left + 66, r.top + 27, r.right - 14, r.top + 51 };
        Label(buffer, ActionTitle(action), title, 15, Colors().text, FW_SEMIBOLD);
        Label(buffer, ActionSubtitle(action), subtitle, 11, Colors().secondary);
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

void DrawSearchIcon(HDC dc, int x, int y) {
    HPEN pen = CreatePen(PS_SOLID, 2, Colors().secondary);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
    Ellipse(dc, x - 6, y - 7, x + 7, y + 6);
    MoveToEx(dc, x + 5, y + 5, nullptr); LineTo(dc, x + 11, y + 11);
    SelectObject(dc, oldBrush); SelectObject(dc, oldPen); DeleteObject(pen);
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
    RECT brand{ 18, 0, 158, BAR_HEIGHT };
    wchar_t appName[128]{};
    if (g_activeApp && IsWindow(g_activeApp)) {
        wchar_t title[512]{};
        GetWindowTextW(g_activeApp, title, 512);
        std::wstring appLabel(title);
        const size_t separator = appLabel.find_last_of(L"-—");
        if (separator != std::wstring::npos && separator + 1 < appLabel.size()) {
            size_t start = separator + 1; while (start < appLabel.size() && iswspace(appLabel[start])) ++start;
            if (start < appLabel.size()) appLabel = appLabel.substr(start);
        }
        if (appLabel.empty()) appLabel = L"MacosSur";
        wcsncpy_s(appName, appLabel.c_str(), _TRUNCATE);
    }
    else wcscpy_s(appName, L"MacosSur");
    Label(buffer, appName, brand, 14, Colors().text, FW_SEMIBOLD);
    g_appMenuCount = 0;
    if (g_activeApp && IsWindow(g_activeApp)) {
        HMENU appMenu = GetMenu(g_activeApp);
        if (appMenu) {
            HFONT menuFont = CreateFontW(-13, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
            HGDIOBJ oldFont = SelectObject(buffer, menuFont);
            for (int i = 0, count = GetMenuItemCount(appMenu); i < count && i < APP_MENU_MAX; ++i) {
                wchar_t item[96]{};
                if (!GetMenuStringW(appMenu, i, item, 96, MF_BYPOSITION)) continue;
                SIZE extent{}; GetTextExtentPoint32W(buffer, item, static_cast<int>(wcslen(item)), &extent);
                const int left = g_appMenuCount == 0 ? 168 : g_appMenuRects[g_appMenuCount - 1].right + 4;
                RECT itemRect{ left, 3, left + extent.cx + 20, BAR_HEIGHT - 3 };
                const int menuLimit = g_clipboardHistoryEnabled ? min(width - 380, width / 2 - 92) : width - 380;
                if (itemRect.right >= menuLimit) break;
                g_appMenuRects[g_appMenuCount] = itemRect;
                g_appMenuPositions[g_appMenuCount] = i;
                ++g_appMenuCount;
                if (GetMenuState(appMenu, i, MF_BYPOSITION) & (MF_DISABLED | MF_GRAYED)) SetTextColor(buffer, Colors().secondary);
                else SetTextColor(buffer, Colors().text);
                RECT textRect{ itemRect.left + 10, itemRect.top, itemRect.right - 10, itemRect.bottom };
                SetBkMode(buffer, TRANSPARENT);
                DrawTextW(buffer, item, -1, &textRect, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_END_ELLIPSIS);
            }
            SelectObject(buffer, oldFont); DeleteObject(menuFont);
        }
    }
    if (g_clipboardHistoryEnabled) {
        RECT island{ width / 2 - 86, 3, width / 2 + 86, BAR_HEIGHT - 3 };
        Rounded(buffer, island, 15, Colors().card);
        std::wstring islandText = L"Clipboard";
        if (!g_clipboardHistory.empty()) {
            islandText += L"  ·  ";
            std::wstring preview = g_clipboardHistory.front();
            for (wchar_t& ch : preview) if (ch == L'\r' || ch == L'\n' || ch == L'\t') ch = L' ';
            if (preview.size() > 18) preview = preview.substr(0, 18) + L"…";
            islandText += preview;
        }
        RECT islandLabel{ island.left + 8, island.top, island.right - 8, island.bottom };
        CenterLabel(buffer, islandText.c_str(), islandLabel, 10, Colors().text, FW_MEDIUM);
    }
    SYSTEMTIME now{}; GetLocalTime(&now);
    wchar_t clockText[24]{}; swprintf_s(clockText, L"%02u:%02u", now.wHour, now.wMinute);
    RECT clock{ width - 370, 0, width - 300, BAR_HEIGHT };
    Label(buffer, clockText, clock, 12, Colors().text);
    DrawSearchIcon(buffer, width - 278, BAR_HEIGHT / 2);
    DrawQuickIcon(buffer, Network, width - 245, BAR_HEIGHT / 2);
    DrawQuickIcon(buffer, Sound, width - 213, BAR_HEIGHT / 2);
    int x = width - 187;
    DrawBattery(buffer, x, BAR_HEIGHT / 2);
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

void CALLBACK ForegroundChanged(HWINEVENTHOOK, DWORD, HWND hwnd, LONG, LONG, DWORD, DWORD) {
    if (!hwnd) return;
    DWORD processId = 0; GetWindowThreadProcessId(hwnd, &processId);
    if (processId == GetCurrentProcessId()) return;
    g_activeApp = hwnd;
    if (g_bar) InvalidateRect(g_bar, nullptr, FALSE);
}

RECT DockButton(int index) {
    if (g_dockPosition != 0) {
        const int top = 6 + index * 68;
        return RECT{ 15, top, 71, top + 60 };
    }
    const int left = 30 + index * 92;
    return RECT{ left, 8, left + 56, 68 };
}

int DockWidth() { return g_dockPosition == 0 ? DOCK_WIDTH : DOCK_VERTICAL_WIDTH; }
int DockHeight() { return g_dockPosition == 0 ? DOCK_HEIGHT : DOCK_VERTICAL_HEIGHT; }

void PlaceDock() {
    if (!g_dock) return;
    HMONITOR monitor = MonitorFromPoint({ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
    const int width = DockWidth(), height = DockHeight();
    int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - width) / 2;
    int y = info.rcWork.bottom - height - 8;
    if (g_dockPosition == 1) { x = info.rcWork.left + 8; y = info.rcWork.top + ((info.rcWork.bottom - info.rcWork.top) - height) / 2; }
    else if (g_dockPosition == 2) { x = info.rcWork.right - width - 8; y = info.rcWork.top + ((info.rcWork.bottom - info.rcWork.top) - height) / 2; }
    SetWindowPos(g_dock, HWND_TOPMOST, x, y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetWindowRgn(g_dock, CreateRoundRectRgn(0, 0, width + 1, height + 1, 26, 26), TRUE);
    InvalidateRect(g_dock, nullptr, FALSE);
}

void UpdateDockAutoHide() {
    if (!g_dock || !IsWindow(g_dock)) return;
    if (!g_dockAutoHide) {
        if (!IsWindowVisible(g_dock)) ShowWindow(g_dock, SW_SHOWNOACTIVATE);
        return;
    }
    POINT cursor{}; GetCursorPos(&cursor);
    HMONITOR monitor = MonitorFromWindow(g_dock, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO info{ sizeof(info) };
    if (!GetMonitorInfoW(monitor, &info)) return;
    if (IsWindowVisible(g_dock)) {
        RECT dock{}; GetWindowRect(g_dock, &dock); InflateRect(&dock, 8, 8);
        if (!PtInRect(&dock, cursor)) ShowWindow(g_dock, SW_HIDE);
        return;
    }
    bool atEdge = false;
    if (g_dockPosition == 0) atEdge = cursor.x >= info.rcWork.left && cursor.x < info.rcWork.right && cursor.y >= info.rcWork.bottom - 4;
    else if (g_dockPosition == 1) atEdge = cursor.y >= info.rcWork.top && cursor.y < info.rcWork.bottom && cursor.x <= info.rcWork.left + 4;
    else atEdge = cursor.y >= info.rcWork.top && cursor.y < info.rcWork.bottom && cursor.x >= info.rcWork.right - 4;
    if (atEdge) ShowWindow(g_dock, SW_SHOWNOACTIVATE);
}

std::vector<std::wstring> RunningProcessNames() {
    std::vector<std::wstring> names;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return names;
    PROCESSENTRY32W entry{ sizeof(entry) };
    if (Process32FirstW(snapshot, &entry)) {
        do { names.emplace_back(entry.szExeFile); } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return names;
}

bool ProcessNameIsRunning(const std::vector<std::wstring>& processes, const wchar_t* name) {
    return std::any_of(processes.begin(), processes.end(), [name](const std::wstring& item) { return _wcsicmp(item.c_str(), name) == 0; });
}

struct DockWindowSearch { const wchar_t* const* processNames; size_t count; HWND result; };

BOOL CALLBACK FindDockWindow(HWND hwnd, LPARAM parameter) {
    DockWindowSearch* search = reinterpret_cast<DockWindowSearch*>(parameter);
    if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
    wchar_t title[512]{}; if (!GetWindowTextW(hwnd, title, 512)) return TRUE;
    DWORD processId = 0; GetWindowThreadProcessId(hwnd, &processId);
    if (!processId || processId == GetCurrentProcessId()) return TRUE;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return TRUE;
    wchar_t path[MAX_PATH]{}; DWORD length = MAX_PATH;
    bool match = false;
    if (QueryFullProcessImageNameW(process, 0, path, &length)) {
        const wchar_t* base = wcsrchr(path, L'\\'); base = base ? base + 1 : path;
        for (size_t i = 0; i < search->count; ++i) if (_wcsicmp(base, search->processNames[i]) == 0) { match = true; break; }
    }
    CloseHandle(process);
    if (match) { search->result = hwnd; return FALSE; }
    return TRUE;
}

HWND FindDockAppWindow(int index) {
    static const wchar_t* files[] = { L"explorer.exe" };
    static const wchar_t* browsers[] = { L"msedge.exe", L"chrome.exe", L"brave.exe" };
    static const wchar_t* notes[] = { L"notepad.exe" };
    DockWindowSearch search{};
    if (index == Finder || index == Downloads || index == Trash) { search.processNames = files; search.count = _countof(files); }
    else if (index == Browser) { search.processNames = browsers; search.count = _countof(browsers); }
    else if (index == Notes) { search.processNames = notes; search.count = _countof(notes); }
    else return nullptr;
    EnumWindows(FindDockWindow, reinterpret_cast<LPARAM>(&search));
    return search.result;
}

bool ActivateOrToggleDockApp(int index) {
    HWND app = FindDockAppWindow(index);
    if (!app) return false;
    if (GetForegroundWindow() == app) ShowWindow(app, SW_MINIMIZE);
    else { ShowWindow(app, SW_RESTORE); SetForegroundWindow(app); }
    return true;
}

void OpenDockAction(int index);
void OpenFinder();

void PaintDock(HDC target) {
    RECT client{}; GetClientRect(g_dock, &client);
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH clear = CreateSolidBrush(RGB(0, 0, 0));
    FillRect(buffer, &client, clear); DeleteObject(clear);
    Rounded(buffer, RECT{ 4, 3, client.right - 4, client.bottom - 3 }, 24, Colors().bg);
    const wchar_t* names[] = { L"Files", L"Web", L"Notes", L"Control", L"Apps", L"Downloads", L"Trash" };
    const wchar_t* marks[] = { L"F", L"W", L"N", L"••", L"▦", L"↓", L"▱" };
    COLORREF accents[] = { RGB(88, 161, 245), RGB(97, 145, 239), RGB(243, 203, 90), Colors().accent, RGB(111, 190, 148), RGB(125, 175, 220), RGB(171, 180, 190) };
    const std::vector<std::wstring> processes = RunningProcessNames();
    for (int i = 0; i < 7; ++i) {
        RECT r = DockButton(i);
        if (g_dockHover == i) Rounded(buffer, RECT{ r.left - 3, r.top - 2, r.right + 3, r.bottom + 1 }, 12, Colors().hover);
        const int magnify = g_dockHover == i ? 4 : 0;
        RECT icon{ r.left + 10 - magnify, r.top + 1 - magnify, r.right - 10 + magnify, r.top + 34 };
        Rounded(buffer, icon, 9, accents[i]);
        RECT mark{ icon.left, icon.top, icon.right, icon.bottom };
        CenterLabel(buffer, marks[i], mark, i == 3 ? 10 : 18, Colors().text, FW_BOLD);
        RECT caption{ r.left - 6, r.top + 36, r.right + 6, r.bottom };
        CenterLabel(buffer, names[i], caption, 10, Colors().secondary);
        bool running = i == Finder ? IsWindowVisible(g_finderWindow) : i == ControlCenter ? IsWindowVisible(g_window) : i == Launchpad ? IsWindowVisible(g_launcher) :
            i == Browser ? ProcessNameIsRunning(processes, L"msedge.exe") || ProcessNameIsRunning(processes, L"chrome.exe") || ProcessNameIsRunning(processes, L"brave.exe") :
            i == Notes ? ProcessNameIsRunning(processes, L"notepad.exe") : ProcessNameIsRunning(processes, L"explorer.exe");
        if (running) {
            HBRUSH dot = CreateSolidBrush(g_dockHover == i ? Colors().text : Colors().accent);
            HGDIOBJ old = SelectObject(buffer, dot);
            Ellipse(buffer, r.left + 25, r.bottom + 1, r.left + 31, r.bottom + 7);
            SelectObject(buffer, old); DeleteObject(dot);
        }
    }
    BitBlt(target, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

Action HitTest(POINT point) {
    for (Action action : { TouchKeyboard, LockScreen, Network, Bluetooth, Display, Sound, LockScreenSettings }) {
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

void OpenSystemAction(Action action) {
    const wchar_t* uri = action == Network ? L"ms-settings:network-wifi" :
        action == Bluetooth ? L"ms-settings:bluetooth" :
        action == Display ? L"ms-settings:display" :
        action == Sound ? L"ms-settings:sound" : nullptr;
    if (uri) ShellExecuteW(nullptr, L"open", uri, nullptr, nullptr, SW_SHOWNORMAL);
}

void HidePanel() { ShowWindow(g_window, SW_HIDE); }
void HandleHotCorners();

void ApplyWindowTitleTheme(HWND hwnd) {
    if (!IsWindow(hwnd)) return;
    constexpr DWORD useDarkModeAttribute = 20;
    constexpr DWORD captionColorAttribute = 35;
    constexpr DWORD textColorAttribute = 36;
    const DWORD pid = [] (HWND window) { DWORD value = 0; GetWindowThreadProcessId(window, &value); return value; }(hwnd);
    auto state = std::find_if(g_originalWindowTitleStates.begin(), g_originalWindowTitleStates.end(),
        [hwnd, pid](const WindowTitleState& value) { return value.hwnd == hwnd && value.processId == pid; });
    if (g_windowTitleTheme) {
        if (state == g_originalWindowTitleStates.end()) {
            WindowTitleState original{}; original.hwnd = hwnd; original.processId = pid;
            original.hasDark = SUCCEEDED(DwmGetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(useDarkModeAttribute), &original.dark, sizeof(original.dark)));
            original.hasCaption = SUCCEEDED(DwmGetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(captionColorAttribute), &original.caption, sizeof(original.caption)));
            original.hasText = SUCCEEDED(DwmGetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(textColorAttribute), &original.text, sizeof(original.text)));
            g_originalWindowTitleStates.push_back(original);
        }
        const BOOL dark = g_themeIndex != 0;
        const COLORREF caption = Colors().bg, text = Colors().text;
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(useDarkModeAttribute), &dark, sizeof(dark));
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(captionColorAttribute), &caption, sizeof(caption));
        DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(textColorAttribute), &text, sizeof(text));
    }
    else if (state != g_originalWindowTitleStates.end()) {
        if (state->hasDark) DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(useDarkModeAttribute), &state->dark, sizeof(state->dark));
        if (state->hasCaption) DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(captionColorAttribute), &state->caption, sizeof(state->caption));
        if (state->hasText) DwmSetWindowAttribute(hwnd, static_cast<DWMWINDOWATTRIBUTE>(textColorAttribute), &state->text, sizeof(state->text));
        g_originalWindowTitleStates.erase(state);
    }
}

BOOL CALLBACK ApplyTitleThemeToVisibleWindows(HWND hwnd, LPARAM) {
    if (!IsWindowVisible(hwnd)) return TRUE;
    DWORD processId = 0; GetWindowThreadProcessId(hwnd, &processId);
    if (processId == GetCurrentProcessId()) return TRUE;
    if ((GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CAPTION) == 0) return TRUE;
    ApplyWindowTitleTheme(hwnd);
    return TRUE;
}

void RefreshWindowTitleTheme() {
    if (g_windowTitleTheme) EnumWindows(ApplyTitleThemeToVisibleWindows, 0);
    else {
        while (!g_originalWindowTitleStates.empty()) {
            HWND hwnd = g_originalWindowTitleStates.back().hwnd;
            DWORD currentPid = 0; if (IsWindow(hwnd)) GetWindowThreadProcessId(hwnd, &currentPid);
            if (IsWindow(hwnd) && currentPid == g_originalWindowTitleStates.back().processId) ApplyWindowTitleTheme(hwnd);
            else g_originalWindowTitleStates.pop_back();
        }
    }
}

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

void CaptureClipboardText() {
    if (!g_clipboardHistoryEnabled || !OpenClipboard(g_window)) return;
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (data) {
        const wchar_t* text = static_cast<const wchar_t*>(GlobalLock(data));
        if (text) {
            const size_t allocatedChars = static_cast<size_t>(GlobalSize(data) / sizeof(wchar_t));
            const size_t length = wcsnlen_s(text, min(allocatedChars, static_cast<size_t>(4096)));
            if (length) {
                std::wstring item(text, length);
                auto existing = std::find(g_clipboardHistory.begin(), g_clipboardHistory.end(), item);
                if (existing != g_clipboardHistory.end()) g_clipboardHistory.erase(existing);
                g_clipboardHistory.insert(g_clipboardHistory.begin(), std::move(item));
                if (g_clipboardHistory.size() > 5) g_clipboardHistory.resize(5);
            }
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
}

void SetClipboardText(const std::wstring& item) {
    if (!OpenClipboard(g_window)) return;
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (item.size() + 1) * sizeof(wchar_t));
    if (memory) {
        void* data = GlobalLock(memory);
        if (data) {
            memcpy(data, item.c_str(), (item.size() + 1) * sizeof(wchar_t)); GlobalUnlock(memory);
            EmptyClipboard();
            if (!SetClipboardData(CF_UNICODETEXT, memory)) GlobalFree(memory);
        }
        else GlobalFree(memory);
    }
    CloseClipboard();
}

void ShowClipboardMenu() {
    if (g_clipboardHistory.empty()) return;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 90, L"Recent clipboard text · stored in memory");
    for (size_t i = 0; i < g_clipboardHistory.size(); ++i) {
        std::wstring caption = g_clipboardHistory[i];
        for (wchar_t& ch : caption) if (ch == L'\r' || ch == L'\n' || ch == L'\t') ch = L' ';
        if (caption.size() > 64) caption = caption.substr(0, 64) + L"…";
        size_t pos = 0;
        while ((pos = caption.find(L'&', pos)) != std::wstring::npos) { caption.insert(pos, 1, L'&'); pos += 2; }
        AppendMenuW(menu, MF_STRING, static_cast<UINT>(100 + i), caption.c_str());
    }
    POINT point{}; GetCursorPos(&point);
    SetForegroundWindow(g_window);
    UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, g_window, nullptr);
    DestroyMenu(menu);
    if (command >= 100 && command < 100 + g_clipboardHistory.size()) SetClipboardText(g_clipboardHistory[command - 100]);
}

void ShowTrayMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"Open Control Center");
    AppendMenuW(menu, MF_STRING, 3, L"Check for updates");
    HMENU themes = CreatePopupMenu();
    const wchar_t* themeNames[] = { L"Light", L"Glass", L"Dark", L"Midnight", L"WacOS style" };
    for (int i = 0; i < 5; ++i) AppendMenuW(themes, MF_STRING | (g_themeIndex == i ? MF_CHECKED : 0), 10 + i, themeNames[i]);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(themes), L"Appearance");
    HMENU dockMenu = CreatePopupMenu();
    const wchar_t* dockNames[] = { L"Bottom", L"Left", L"Right" };
    for (int i = 0; i < 3; ++i) AppendMenuW(dockMenu, MF_STRING | (g_dockPosition == i ? MF_CHECKED : 0), 20 + i, dockNames[i]);
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(dockMenu), L"Dock position");
    AppendMenuW(menu, MF_STRING | (g_dockAutoHide ? MF_CHECKED : 0), 8, L"Automatically hide Dock");
    AppendMenuW(menu, MF_STRING | (g_hotCorners ? MF_CHECKED : 0), 4, L"Enable Hot Corners");
    AppendMenuW(menu, MF_STRING | (g_windowTitleTheme ? MF_CHECKED : 0), 5, L"Theme window title bars");
    AppendMenuW(menu, MF_STRING | (g_clipboardHistoryEnabled ? MF_CHECKED : 0), 6, L"Clipboard history (text)");
    AppendMenuW(menu, MF_STRING | (g_startOnLogin ? MF_CHECKED : 0), 7, L"Start MacosSur at sign-in (this EXE location)");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 2, L"Exit MacosSur");
    POINT point{}; GetCursorPos(&point);
    SetForegroundWindow(g_window);
    UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, g_window, nullptr);
    DestroyMenu(menu);
    if (command == 1) ShowPanel();
    else if (command == 3) ShellExecuteW(nullptr, L"open", L"https://github.com/suragms/MacosSur/releases/latest", nullptr, nullptr, SW_SHOWNORMAL);
    else if (command == 4) { g_hotCorners = !g_hotCorners; g_activeCorner = -1; g_cornerTriggered = false; SavePreference(L"Desktop", L"HotCorners", g_hotCorners ? 1 : 0); }
    else if (command == 5) { g_windowTitleTheme = !g_windowTitleTheme; SavePreference(L"Desktop", L"WindowTitleTheme", g_windowTitleTheme ? 1 : 0); RefreshWindowTitleTheme(); }
    else if (command == 6) {
        g_clipboardHistoryEnabled = !g_clipboardHistoryEnabled;
        if (g_clipboardHistoryEnabled) AddClipboardFormatListener(g_window);
        else { RemoveClipboardFormatListener(g_window); g_clipboardHistory.clear(); }
        if (g_bar) InvalidateRect(g_bar, nullptr, FALSE);
    }
    else if (command == 7) {
        const bool enabled = !g_startOnLogin;
        if (SetAutoStartEnabled(enabled)) g_startOnLogin = enabled;
        else MessageBoxW(g_window, L"Windows could not update MacosSur's per-user sign-in setting.", L"MacosSur", MB_OK | MB_ICONERROR);
    }
    else if (command == 8) {
        g_dockAutoHide = !g_dockAutoHide;
        SavePreference(L"Dock", L"AutoHide", g_dockAutoHide ? 1 : 0);
        UpdateDockAutoHide();
    }
    else if (command >= 10 && command <= 14) {
        g_themeIndex = static_cast<int>(command - 10);
        g_glassTheme = g_themeIndex == 1 || g_themeIndex == 4;
        SavePreference(L"Appearance", L"Theme", g_themeIndex);
        for (HWND hwnd : { g_window, g_bar, g_dock, g_launcher, g_searchWindow, g_previewWindow, g_stageWindow, g_finderWindow }) {
            if (hwnd) { SetLayeredWindowAttributes(hwnd, 0, Colors().opacity, LWA_ALPHA); InvalidateRect(hwnd, nullptr, FALSE); }
        }
        if (g_searchWindow) {
            if (g_searchEditBrush) DeleteObject(g_searchEditBrush);
            g_searchEditBrush = CreateSolidBrush(Colors().card);
            InvalidateRect(g_searchEdit, nullptr, TRUE);
        }
        if (g_finderWindow) {
            if (g_finderEditBrush) DeleteObject(g_finderEditBrush);
            g_finderEditBrush = CreateSolidBrush(Colors().card);
            InvalidateRect(g_finderAddress, nullptr, TRUE);
        }
        if (g_windowTitleTheme) RefreshWindowTitleTheme();
    }
    else if (command >= 20 && command <= 22) { g_dockPosition = static_cast<int>(command - 20); SavePreference(L"Dock", L"Position", g_dockPosition); PlaceDock(); }
    else if (command == 2) DestroyWindow(g_window);
}

void OpenDockAction(int index) {
    if (index == Finder) { OpenFinder(); return; }
    if (ActivateOrToggleDockApp(index)) return;
    if (index == Browser) {
        HINSTANCE result = ShellExecuteW(nullptr, L"open", L"msedge.exe", nullptr, nullptr, SW_SHOWNORMAL);
        if ((INT_PTR)result <= 32) ShellExecuteW(nullptr, L"open", L"https://www.bing.com", nullptr, nullptr, SW_SHOWNORMAL);
    }
    else if (index == Notes) ShellExecuteW(nullptr, L"open", L"notepad.exe", nullptr, nullptr, SW_SHOWNORMAL);
    else if (index == ControlCenter) ShowPanel();
    else if (index == Downloads) {
        PWSTR path = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, KF_FLAG_DEFAULT, nullptr, &path))) {
            ShellExecuteW(nullptr, L"open", path, nullptr, nullptr, SW_SHOWNORMAL);
            CoTaskMemFree(path);
        }
    }
    else if (index == Trash) ShellExecuteW(nullptr, L"open", L"explorer.exe", L"shell:RecycleBinFolder", nullptr, SW_SHOWNORMAL);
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
        if (g_launcher) { g_launcherScroll = 0; g_launcherHover = -1; SetLayeredWindowAttributes(g_launcher, 0, Colors().opacity, LWA_ALPHA); ShowWindow(g_launcher, SW_SHOWNORMAL); SetForegroundWindow(g_launcher); }
    }
}

struct DownloadEntry { std::wstring path, name; FILETIME modified; };

void ShowDownloadsStack() {
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_Downloads, KF_FLAG_DEFAULT, nullptr, &folder))) return;
    std::wstring pattern = std::wstring(folder) + L"\\*";
    std::vector<DownloadEntry> entries;
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (data.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) continue;
            entries.push_back({ std::wstring(folder) + L"\\" + data.cFileName, data.cFileName, data.ftLastWriteTime });
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    CoTaskMemFree(folder);
    std::sort(entries.begin(), entries.end(), [](const DownloadEntry& a, const DownloadEntry& b) {
        return CompareFileTime(&a.modified, &b.modified) > 0;
    });
    HMENU menu = CreatePopupMenu();
    const size_t count = min(entries.size(), static_cast<size_t>(8));
    if (!count) AppendMenuW(menu, MF_STRING | MF_GRAYED, 900, L"Downloads folder is empty");
    for (size_t i = 0; i < count; ++i) {
        std::wstring label = entries[i].name;
        for (wchar_t& ch : label) if (ch == L'\r' || ch == L'\n' || ch == L'\t') ch = L' ';
        size_t amp = 0; while ((amp = label.find(L'&', amp)) != std::wstring::npos) { label.insert(amp, 1, L'&'); amp += 2; }
        AppendMenuW(menu, MF_STRING, static_cast<UINT>(1000 + i), label.c_str());
    }
    POINT point{}; GetCursorPos(&point);
    SetForegroundWindow(g_window);
    UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, g_window, nullptr);
    DestroyMenu(menu);
    if (command >= 1000 && command < 1000 + count) ShellExecuteW(nullptr, L"open", entries[command - 1000].path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

struct LauncherApp { const wchar_t* name; const wchar_t* command; const wchar_t* fallback = nullptr; };
constexpr LauncherApp LAUNCHER_APPS[] = {
    { L"File Explorer", L"explorer.exe" }, { L"Microsoft Edge", L"msedge.exe" }, { L"Notepad", L"notepad.exe" },
    { L"Calculator", L"calc.exe" }, { L"Settings", L"ms-settings:" }, { L"Paint", L"mspaint.exe" },
    { L"Task View", nullptr }, { L"Touch Keyboard", L"TabTip.exe" }, { L"Control Center", nullptr },
    { L"Search", nullptr }, { L"Widgets", L"ms-widgets:" }, { L"Voice Typing", nullptr }, { L"Quick Look", nullptr },
    { L"Stage Manager", nullptr }, { L"AI Assistant", L"https://copilot.microsoft.com" },
    { L"Calendar", L"outlookcal:", L"https://outlook.live.com/calendar/0/view/month" },
    { L"Clock", L"ms-clock:", L"timedate.cpl" }, { L"Weather", L"msnweather:", L"https://www.msn.com/weather/forecast" },
    { L"Activity Monitor", L"taskmgr.exe" }, { L"Contacts", L"ms-people:", L"https://outlook.live.com/people/" },
    { L"Force Quit", L"taskmgr.exe" }, { L"Music", L"mswindowsmusic:", L"https://music.youtube.com/" },
    { L"Photos", L"ms-photos:", L"https://photos.onedrive.com/" },
    { L"Reminders", L"ms-to-do:", L"https://to-do.live.com/tasks" },
    { L"Screenshot", L"ms-screenclip:", L"SnippingTool.exe" },
    { L"QuickTime Player", L"wmplayer.exe", L"mswindowsmusic:" },
    { L"Terminal", L"wt.exe", L"powershell.exe" },
    { L"Time Machine", L"ms-settings:backup", L"control.exe" }
};
constexpr int LAUNCHER_APP_COUNT = static_cast<int>(_countof(LAUNCHER_APPS));
int LauncherMaxScroll() {
    const int rows = (LAUNCHER_APP_COUNT + LAUNCHER_COLUMNS - 1) / LAUNCHER_COLUMNS;
    return max(0, rows - LAUNCHER_VISIBLE_ROWS);
}

void OpenSpotlight();
void OpenQuickLook();
void OpenStageManager();
void OpenForceQuit();
void OpenActivityMonitor();

void SendWindowsShortcut(WORD key) {
    INPUT keys[4]{};
    keys[0].type = INPUT_KEYBOARD; keys[0].ki.wVk = VK_LWIN;
    keys[1].type = INPUT_KEYBOARD; keys[1].ki.wVk = key;
    keys[2].type = INPUT_KEYBOARD; keys[2].ki.wVk = key; keys[2].ki.dwFlags = KEYEVENTF_KEYUP;
    keys[3].type = INPUT_KEYBOARD; keys[3].ki.wVk = VK_LWIN; keys[3].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(4, keys, sizeof(INPUT));
}

void HandleHotCorners() {
    if (!g_hotCorners) return;
    POINT cursor{}; GetCursorPos(&cursor);
    HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{ sizeof(info) };
    if (!GetMonitorInfoW(monitor, &info)) return;
    constexpr int edge = 3;
    int corner = -1;
    if (cursor.x <= info.rcMonitor.left + edge && cursor.y <= info.rcMonitor.top + edge) corner = 0;
    else if (cursor.x >= info.rcMonitor.right - edge - 1 && cursor.y <= info.rcMonitor.top + edge) corner = 1;
    else if (cursor.x <= info.rcMonitor.left + edge && cursor.y >= info.rcMonitor.bottom - edge - 1) corner = 2;
    else if (cursor.x >= info.rcMonitor.right - edge - 1 && cursor.y >= info.rcMonitor.bottom - edge - 1) corner = 3;
    if (corner != g_activeCorner) { g_activeCorner = corner; g_cornerTriggered = false; }
    if (corner < 0 || g_cornerTriggered) return;
    g_cornerTriggered = true;
    if (corner == 0) SendWindowsShortcut(VK_TAB);
    else if (corner == 1) OpenSpotlight();
    else if (corner == 2) OpenDockAction(Launchpad);
    else ShowPanel();
}

void LaunchApp(int index) {
    if (index == 6) SendWindowsShortcut(VK_TAB);
    else if (index == 8) ShowPanel();
    else if (index == 9) OpenSpotlight();
    else if (index == 11) SendWindowsShortcut('H');
    else if (index == 12) OpenQuickLook();
    else if (index == 13) OpenStageManager();
    else if (index == 18) OpenActivityMonitor();
    else if (index == 20) OpenForceQuit();
    else if (index >= 0 && index < LAUNCHER_APP_COUNT && LAUNCHER_APPS[index].command) {
        HINSTANCE result = ShellExecuteW(nullptr, L"open", LAUNCHER_APPS[index].command, nullptr, nullptr, SW_SHOWNORMAL);
        if ((INT_PTR)result <= 32 && LAUNCHER_APPS[index].fallback)
            ShellExecuteW(nullptr, L"open", LAUNCHER_APPS[index].fallback, nullptr, nullptr, SW_SHOWNORMAL);
    }
}

std::wstring Lower(std::wstring value) {
    for (wchar_t& ch : value) ch = static_cast<wchar_t>(std::towlower(ch));
    return value;
}

int MatchingApp(const std::wstring& query) {
    if (query.empty()) return -1;
    const std::wstring needle = Lower(query);
    int partial = -1;
    for (int i = 0; i < LAUNCHER_APP_COUNT; ++i) {
        if (i == 9) continue;
        const std::wstring name = Lower(LAUNCHER_APPS[i].name);
        if (name == needle) return i;
        if (partial < 0 && name.find(needle) != std::wstring::npos) partial = i;
    }
    return partial;
}

void FindStartMenuShortcut(const std::wstring& folder, const std::wstring& needle, std::wstring& exact, std::wstring& partial, int depth) {
    if (depth > 8 || !exact.empty()) return;
    WIN32_FIND_DATAW entry{};
    const std::wstring pattern = folder + L"\\*";
    HANDLE find = FindFirstFileW(pattern.c_str(), &entry);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        if (wcscmp(entry.cFileName, L".") == 0 || wcscmp(entry.cFileName, L"..") == 0) continue;
        const std::wstring path = folder + L"\\" + entry.cFileName;
        if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0)
                FindStartMenuShortcut(path, needle, exact, partial, depth + 1);
        }
        else {
            const size_t extension = path.find_last_of(L'.');
            if (extension == std::wstring::npos || _wcsicmp(path.c_str() + extension, L".lnk") != 0) continue;
            std::wstring name = entry.cFileName;
            name.resize(name.find_last_of(L'.'));
            const std::wstring lowered = Lower(name);
            if (lowered == needle) { exact = path; break; }
            if (partial.empty() && lowered.find(needle) != std::wstring::npos) partial = path;
        }
    } while (FindNextFileW(find, &entry));
    FindClose(find);
}

bool LaunchStartMenuShortcut(const std::wstring& query) {
    const std::wstring needle = Lower(query);
    if (needle.empty()) return false;
    std::wstring exact, partial;
    for (const KNOWNFOLDERID* folderId : { &FOLDERID_Programs, &FOLDERID_CommonPrograms }) {
        PWSTR path = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(*folderId, KF_FLAG_DEFAULT, nullptr, &path))) {
            FindStartMenuShortcut(path, needle, exact, partial, 0);
            CoTaskMemFree(path);
        }
        if (!exact.empty()) break;
    }
    const std::wstring& match = exact.empty() ? partial : exact;
    if (match.empty()) return false;
    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", match.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
}

void UpdateSpotlightHint() {
    if (!g_searchEdit || !g_searchHint) return;
    int length = GetWindowTextLengthW(g_searchEdit);
    std::wstring query(static_cast<size_t>(length) + 1, L'\0');
    if (length) GetWindowTextW(g_searchEdit, &query[0], length + 1);
    query.resize(length);
    int match = MatchingApp(query);
    std::wstring hint = query.empty() ? L"Search apps and files on this PC" :
        match >= 0 ? std::wstring(L"Open ") + LAUNCHER_APPS[match].name + L"  ·  Press Enter" :
        L"Open installed apps or search files  ·  Press Enter";
    SetWindowTextW(g_searchHint, hint.c_str());
}

void RunSpotlightQuery() {
    if (!g_searchEdit) return;
    int length = GetWindowTextLengthW(g_searchEdit);
    if (length <= 0) return;
    std::wstring query(static_cast<size_t>(length) + 1, L'\0');
    GetWindowTextW(g_searchEdit, &query[0], length + 1);
    query.resize(length);
    int match = MatchingApp(query);
    if (match >= 0) { LaunchApp(match); return; }
    if (LaunchStartMenuShortcut(query)) return;

    int byteCount = WideCharToMultiByte(CP_UTF8, 0, query.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (byteCount <= 1) return;
    std::string utf8(static_cast<size_t>(byteCount), '\0');
    WideCharToMultiByte(CP_UTF8, 0, query.c_str(), -1, &utf8[0], byteCount, nullptr, nullptr);
    utf8.resize(byteCount - 1);
    const char hex[] = "0123456789ABCDEF";
    std::wstring uri = L"search-ms:query=";
    for (unsigned char ch : utf8) {
        if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' || ch == '_' || ch == '.')
            uri.push_back(static_cast<wchar_t>(ch));
        else if (ch == ' ') uri += L"%20";
        else { uri.push_back(L'%'); uri.push_back(hex[ch >> 4]); uri.push_back(hex[ch & 15]); }
    }
    ShellExecuteW(nullptr, L"open", uri.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void PaintSpotlight(HDC target) {
    RECT client{ 0, 0, SEARCH_WIDTH, SEARCH_HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, SEARCH_WIDTH, SEARCH_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT title{ 23, 11, SEARCH_WIDTH - 20, 37 };
    Label(buffer, L"Spotlight", title, 15, Colors().secondary, FW_SEMIBOLD);
    DrawSearchIcon(buffer, 29, 59);
    RECT line{ 52, 39, SEARCH_WIDTH - 22, 80 };
    Rounded(buffer, line, 10, Colors().card);
    BitBlt(target, 0, 0, SEARCH_WIDTH, SEARCH_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

LRESULT CALLBACK SearchEditProc(HWND edit, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_KEYDOWN && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        SendMessageW(GetParent(edit), WM_APP + 2, wParam, 0); return 0;
    }
    return CallWindowProcW(g_searchEditOriginalProc, edit, message, wParam, lParam);
}

LRESULT CALLBACK SearchProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: {
        g_searchEditBrush = CreateSolidBrush(Colors().card);
        g_searchEdit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            63, 43, SEARCH_WIDTH - 95, 32, window, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
        g_searchHint = CreateWindowExW(0, L"STATIC", L"Search apps and files on this PC", WS_CHILD | WS_VISIBLE,
            24, 86, SEARCH_WIDTH - 42, 24, window, reinterpret_cast<HMENU>(2), GetModuleHandleW(nullptr), nullptr);
        HFONT font = CreateFontW(-18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
        SendMessageW(g_searchEdit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        g_searchEditOriginalProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_searchEdit, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(SearchEditProc)));
        UpdateSpotlightHint(); return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == 1 && HIWORD(wParam) == EN_UPDATE) UpdateSpotlightHint();
        return 0;
    case WM_APP + 2:
        if (wParam == VK_RETURN) RunSpotlightQuery();
        if (wParam == VK_RETURN || wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE);
        return 0;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        SetTextColor(reinterpret_cast<HDC>(wParam), Colors().text);
        SetBkColor(reinterpret_cast<HDC>(wParam), Colors().card);
        return reinterpret_cast<LRESULT>(g_searchEditBrush);
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintSpotlight(dc); EndPaint(window, &ps); return 0; }
    case WM_ACTIVATE: if (LOWORD(wParam) == WA_INACTIVE) ShowWindow(window, SW_HIDE); return 0;
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY:
        if (g_searchEdit) { HFONT font = reinterpret_cast<HFONT>(SendMessageW(g_searchEdit, WM_GETFONT, 0, 0)); if (font) DeleteObject(font); }
        if (g_searchEditBrush) { DeleteObject(g_searchEditBrush); g_searchEditBrush = nullptr; }
        g_searchEdit = nullptr; g_searchHint = nullptr; g_searchWindow = nullptr; return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenSpotlight() {
    if (!g_searchWindow || !IsWindow(g_searchWindow)) {
        HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
        int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - SEARCH_WIDTH) / 2;
        int y = info.rcMonitor.top + BAR_HEIGHT + 8;
        g_searchWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, SEARCH_CLASS_NAME,
            L"MacosSur Spotlight", WS_POPUP, x, y, SEARCH_WIDTH, SEARCH_HEIGHT, nullptr, nullptr,
            GetModuleHandleW(nullptr), nullptr);
        if (g_searchWindow) SetWindowRgn(g_searchWindow, CreateRoundRectRgn(0, 0, SEARCH_WIDTH + 1, SEARCH_HEIGHT + 1, 18, 18), TRUE);
    }
    if (g_searchWindow) {
        SetLayeredWindowAttributes(g_searchWindow, 0, Colors().opacity, LWA_ALPHA);
        SetWindowTextW(g_searchEdit, L"");
        UpdateSpotlightHint(); ShowWindow(g_searchWindow, SW_SHOWNORMAL);
        SetForegroundWindow(g_searchWindow); SetFocus(g_searchEdit);
    }
}

bool IsImageFile(const std::wstring& path) {
    const size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos) return false;
    const std::wstring ext = Lower(path.substr(dot));
    return ext == L".png" || ext == L".jpg" || ext == L".jpeg" || ext == L".bmp" || ext == L".gif" || ext == L".tif" || ext == L".tiff";
}

bool IsTextFile(const std::wstring& path) {
    const size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos) return false;
    const std::wstring ext = Lower(path.substr(dot));
    return ext == L".txt" || ext == L".md" || ext == L".log" || ext == L".csv" || ext == L".json" ||
        ext == L".xml" || ext == L".html" || ext == L".css" || ext == L".js" || ext == L".cpp" ||
        ext == L".h" || ext == L".ini" || ext == L".yml" || ext == L".yaml";
}

void ReadTextFile(const std::wstring& path) {
    g_previewText.clear();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    std::vector<char> bytes(128 * 1024);
    DWORD read = 0;
    ReadFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr);
    CloseHandle(file);
    if (read >= 2 && static_cast<unsigned char>(bytes[0]) == 0xFF && static_cast<unsigned char>(bytes[1]) == 0xFE) {
        size_t chars = (read - 2) / sizeof(wchar_t);
        g_previewText.resize(chars);
        if (chars) memcpy(&g_previewText[0], bytes.data() + 2, chars * sizeof(wchar_t));
    }
    else {
        const char* data = bytes.data(); int size = static_cast<int>(read);
        if (read >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF && static_cast<unsigned char>(bytes[1]) == 0xBB && static_cast<unsigned char>(bytes[2]) == 0xBF) { data += 3; size -= 3; }
        int chars = size > 0 ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, data, size, nullptr, 0) : 0;
        UINT codePage = CP_UTF8;
        if (chars <= 0 && size > 0) { codePage = CP_ACP; chars = MultiByteToWideChar(codePage, 0, data, size, nullptr, 0); }
        if (chars > 0) {
            g_previewText.resize(chars);
            MultiByteToWideChar(codePage, 0, data, size, &g_previewText[0], chars);
        }
    }
    if (read == bytes.size()) g_previewText += L"\r\n\r\n[Preview limited to the first 128 KB]";
}

void PaintQuickLook(HDC target) {
    RECT client{ 0, 0, PREVIEW_WIDTH, PREVIEW_HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, PREVIEW_WIDTH, PREVIEW_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    const wchar_t* fileName = wcsrchr(g_previewPath.c_str(), L'\\');
    fileName = fileName ? fileName + 1 : g_previewPath.c_str();
    RECT title{ 24, 16, PREVIEW_WIDTH - 62, 48 };
    Label(buffer, fileName, title, 18, Colors().text, FW_SEMIBOLD);
    RECT closeBox{ PREVIEW_WIDTH - 44, 14, PREVIEW_WIDTH - 18, 42 };
    CenterLabel(buffer, L"×", closeBox, 22, Colors().secondary);
    RECT body{ 24, 58, PREVIEW_WIDTH - 24, PREVIEW_HEIGHT - 68 };
    Rounded(buffer, body, 12, Colors().card);
    if (g_previewImage && g_previewImage->GetLastStatus() == Gdiplus::Ok) {
        Gdiplus::Graphics graphics(buffer);
        const UINT iw = g_previewImage->GetWidth(), ih = g_previewImage->GetHeight();
        if (iw && ih) {
            const float scale = min((body.right - body.left - 24.0f) / iw, (body.bottom - body.top - 24.0f) / ih);
            const int width = static_cast<int>(iw * scale), height = static_cast<int>(ih * scale);
            const int x = body.left + (body.right - body.left - width) / 2;
            const int y = body.top + (body.bottom - body.top - height) / 2;
            graphics.DrawImage(g_previewImage, x, y, width, height);
        }
    }
    else if (!g_previewText.empty()) {
        RECT content{ body.left + 16, body.top + 14, body.right - 16, body.bottom - 14 };
        HFONT font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
        HGDIOBJ oldFont = SelectObject(buffer, font);
        SetBkMode(buffer, TRANSPARENT); SetTextColor(buffer, Colors().text);
        DrawTextW(buffer, g_previewText.c_str(), static_cast<int>(g_previewText.size()), &content, DT_LEFT | DT_TOP | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(buffer, oldFont); DeleteObject(font);
    }
    else {
        RECT unsupported{ body.left + 18, body.top + 20, body.right - 18, body.bottom - 20 };
        CenterLabel(buffer, L"Preview unavailable for this file type. Use Open in app.", unsupported, 16, Colors().secondary);
    }
    RECT open{ PREVIEW_WIDTH - 154, PREVIEW_HEIGHT - 53, PREVIEW_WIDTH - 22, PREVIEW_HEIGHT - 17 };
    Rounded(buffer, open, 10, Colors().accent);
    CenterLabel(buffer, L"Open in app", open, 13, Colors().text, FW_SEMIBOLD);
    BitBlt(target, 0, 0, PREVIEW_WIDTH, PREVIEW_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

LRESULT CALLBACK PreviewProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintQuickLook(dc); EndPaint(window, &ps); return 0; }
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        RECT closeBox{ PREVIEW_WIDTH - 48, 10, PREVIEW_WIDTH, 48 };
        RECT open{ PREVIEW_WIDTH - 154, PREVIEW_HEIGHT - 53, PREVIEW_WIDTH - 22, PREVIEW_HEIGHT - 17 };
        if (PtInRect(&closeBox, point)) ShowWindow(window, SW_HIDE);
        else if (PtInRect(&open, point)) { ShellExecuteW(nullptr, L"open", g_previewPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL); ShowWindow(window, SW_HIDE); }
        return 0;
    }
    case WM_KEYDOWN: if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE); return 0;
    case WM_ACTIVATE: if (LOWORD(wParam) == WA_INACTIVE) ShowWindow(window, SW_HIDE); return 0;
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY:
        if (g_previewImage) { delete g_previewImage; g_previewImage = nullptr; }
        g_previewWindow = nullptr; return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenQuickLookForPath(const std::wstring& path) {
    if (path.empty()) return;
    g_previewPath = path; g_previewText.clear();
    if (g_previewImage) { delete g_previewImage; g_previewImage = nullptr; }
    if (IsImageFile(g_previewPath) && g_gdiplusToken) {
        g_previewImage = Gdiplus::Image::FromFile(g_previewPath.c_str(), FALSE);
        if (g_previewImage && g_previewImage->GetLastStatus() != Gdiplus::Ok) { delete g_previewImage; g_previewImage = nullptr; }
    }
    else if (IsTextFile(g_previewPath)) ReadTextFile(g_previewPath);
    if (!g_previewWindow || !IsWindow(g_previewWindow)) {
        HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
        int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - PREVIEW_WIDTH) / 2;
        int y = info.rcMonitor.top + ((info.rcMonitor.bottom - info.rcMonitor.top) - PREVIEW_HEIGHT) / 2;
        g_previewWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, PREVIEW_CLASS_NAME,
            L"MacosSur Quick Look", WS_POPUP, x, y, PREVIEW_WIDTH, PREVIEW_HEIGHT, nullptr, nullptr,
            GetModuleHandleW(nullptr), nullptr);
        if (g_previewWindow) SetWindowRgn(g_previewWindow, CreateRoundRectRgn(0, 0, PREVIEW_WIDTH + 1, PREVIEW_HEIGHT + 1, 18, 18), TRUE);
    }
    if (g_previewWindow) {
        SetLayeredWindowAttributes(g_previewWindow, 0, Colors().opacity, LWA_ALPHA);
        SetWindowTextW(g_previewWindow, g_previewPath.c_str());
        InvalidateRect(g_previewWindow, nullptr, TRUE); ShowWindow(g_previewWindow, SW_SHOWNORMAL); SetForegroundWindow(g_previewWindow);
    }
}

void OpenQuickLook() {
    wchar_t path[MAX_PATH]{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog); dialog.hwndOwner = g_launcher;
    dialog.lpstrFilter = L"All files\0*.*\0Images\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tif;*.tiff\0Text files\0*.txt;*.md;*.log;*.csv;*.json;*.xml;*.html;*.css;*.js;*.cpp;*.h;*.ini;*.yml;*.yaml\0";
    dialog.lpstrFile = path; dialog.nMaxFile = MAX_PATH; dialog.lpstrTitle = L"Quick Look — choose a file";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    if (GetOpenFileNameW(&dialog)) OpenQuickLookForPath(path);
}

RECT LauncherAppRect(int index) {
    const int col = index % LAUNCHER_COLUMNS, row = index / LAUNCHER_COLUMNS - g_launcherScroll;
    const int x = 28 + col * 194, y = 104 + row * 75;
    return RECT{ x, y, x + 172, y + 62 };
}

BOOL CALLBACK CollectStageWindows(HWND hwnd, LPARAM) {
    if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
    if (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    DWORD processId = 0; GetWindowThreadProcessId(hwnd, &processId);
    if (!processId || processId == GetCurrentProcessId()) return TRUE;
    wchar_t title[512]{};
    if (!GetWindowTextW(hwnd, title, 512)) return TRUE;
    wchar_t className[128]{}; GetClassNameW(hwnd, className, 128);
    if (wcscmp(className, L"Progman") == 0 || wcscmp(className, L"Shell_TrayWnd") == 0 || wcscmp(className, L"WorkerW") == 0) return TRUE;
    std::wstring app = L"Application";
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (process) {
        wchar_t path[MAX_PATH]{}; DWORD length = MAX_PATH;
        if (QueryFullProcessImageNameW(process, 0, path, &length)) {
            const wchar_t* base = wcsrchr(path, L'\\');
            app = base ? base + 1 : path;
            const size_t dot = app.find_last_of(L'.');
            if (dot != std::wstring::npos) app.resize(dot);
        }
        CloseHandle(process);
    }
    g_stageEntries.push_back({ hwnd, title, app });
    return g_stageEntries.size() < MAX_STAGE_ITEMS;
}

RECT StageCard(int index) {
    const int top = 72 + index * 54;
    return RECT{ 18, top, STAGE_WIDTH - 18, top + 48 };
}

void PaintStageManager(HDC target) {
    RECT client{}; GetClientRect(g_stageWindow, &client);
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT heading{ 24, 18, STAGE_WIDTH - 20, 52 };
    Label(buffer, L"Stage Manager", heading, 22, Colors().text, FW_SEMIBOLD);
    RECT caption{ 26, 48, STAGE_WIDTH - 20, 68 };
    Label(buffer, L"Open windows", caption, 12, Colors().secondary);
    if (g_stageEntries.empty()) {
        RECT empty{ 26, 100, STAGE_WIDTH - 20, 150 };
        Label(buffer, L"No open app windows", empty, 14, Colors().secondary);
    }
    for (int i = 0; i < static_cast<int>(g_stageEntries.size()); ++i) {
        const StageEntry& entry = g_stageEntries[i];
        RECT card = StageCard(i);
        Rounded(buffer, card, 12, g_stageHover == i ? Colors().hover : Colors().card);
        RECT icon{ card.left + 8, card.top + 6, card.left + 44, card.bottom - 6 };
        COLORREF color = RGB(88 + (i * 19) % 100, 130 + (i * 13) % 80, 205);
        Rounded(buffer, icon, 10, color);
        wchar_t initial[2]{ entry.app.empty() ? L'?' : entry.app[0], 0 };
        CenterLabel(buffer, initial, icon, 18, Colors().text, FW_BOLD);
        RECT app{ card.left + 54, card.top + 3, card.right - 8, card.top + 22 };
        RECT title{ card.left + 54, card.top + 22, card.right - 8, card.bottom - 3 };
        Label(buffer, entry.app.c_str(), app, 10, Colors().secondary);
        Label(buffer, entry.title.c_str(), title, 12, Colors().text, FW_SEMIBOLD);
    }
    RECT footer{ 24, client.bottom - 27, STAGE_WIDTH - 20, client.bottom - 7 };
    Label(buffer, L"Click a window to bring it forward  ·  Esc to close", footer, 10, Colors().secondary);
    BitBlt(target, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

LRESULT CALLBACK StageManagerProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_MOUSEMOVE: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) }; int hover = -1;
        for (int i = 0; i < static_cast<int>(g_stageEntries.size()); ++i) { RECT card = StageCard(i); if (PtInRect(&card, point)) hover = i; }
        if (hover != g_stageHover) { g_stageHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        for (int i = 0; i < static_cast<int>(g_stageEntries.size()); ++i) {
            RECT card = StageCard(i); if (!PtInRect(&card, point)) continue;
            HWND target = g_stageEntries[i].hwnd;
            if (IsWindow(target)) { if (IsIconic(target)) ShowWindow(target, SW_RESTORE); SetForegroundWindow(target); }
            ShowWindow(window, SW_HIDE); break;
        }
        return 0;
    }
    case WM_KEYDOWN: if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE); return 0;
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintStageManager(dc); EndPaint(window, &ps); return 0; }
    case WM_ACTIVATE: if (LOWORD(wParam) == WA_INACTIVE) ShowWindow(window, SW_HIDE); return 0;
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY: g_stageWindow = nullptr; g_stageEntries.clear(); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenStageManager() {
    g_stageEntries.clear(); EnumWindows(CollectStageWindows, 0); g_stageHover = -1;
    if (!g_stageWindow || !IsWindow(g_stageWindow)) {
        HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
        int height = min(STAGE_HEIGHT, info.rcWork.bottom - info.rcWork.top - 32);
        int y = info.rcMonitor.top + 42;
        g_stageWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, STAGE_CLASS_NAME,
            L"MacosSur Stage Manager", WS_POPUP, info.rcMonitor.left + 16, y, STAGE_WIDTH, height,
            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (g_stageWindow) SetWindowRgn(g_stageWindow, CreateRoundRectRgn(0, 0, STAGE_WIDTH + 1, height + 1, 18, 18), TRUE);
    }
    if (g_stageWindow) {
        SetLayeredWindowAttributes(g_stageWindow, 0, Colors().opacity, LWA_ALPHA);
        InvalidateRect(g_stageWindow, nullptr, TRUE); ShowWindow(g_stageWindow, SW_SHOWNORMAL); SetForegroundWindow(g_stageWindow);
    }
}

bool IsCurrentUserProcess(DWORD processId) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return false;
    HANDLE targetToken = nullptr, currentToken = nullptr;
    bool sameUser = false;
    if (OpenProcessToken(process, TOKEN_QUERY, &targetToken) && OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &currentToken)) {
        DWORD targetSize = 0, currentSize = 0;
        GetTokenInformation(targetToken, TokenUser, nullptr, 0, &targetSize);
        GetTokenInformation(currentToken, TokenUser, nullptr, 0, &currentSize);
        if (targetSize && currentSize) {
            std::vector<BYTE> targetData(targetSize), currentData(currentSize);
            if (GetTokenInformation(targetToken, TokenUser, targetData.data(), targetSize, &targetSize) &&
                GetTokenInformation(currentToken, TokenUser, currentData.data(), currentSize, &currentSize)) {
                const TOKEN_USER* targetUser = reinterpret_cast<const TOKEN_USER*>(targetData.data());
                const TOKEN_USER* currentUser = reinterpret_cast<const TOKEN_USER*>(currentData.data());
                sameUser = EqualSid(targetUser->User.Sid, currentUser->User.Sid) != FALSE;
            }
        }
    }
    if (targetToken) CloseHandle(targetToken);
    if (currentToken) CloseHandle(currentToken);
    CloseHandle(process);
    return sameUser;
}

bool ForceQuitProcessName(DWORD processId, std::wstring& name) {
    if (!IsCurrentUserProcess(processId)) return false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (!process) return false;
    wchar_t path[MAX_PATH]{}; DWORD length = MAX_PATH;
    const bool readPath = QueryFullProcessImageNameW(process, 0, path, &length) != FALSE;
    CloseHandle(process);
    if (!readPath) return false;
    const wchar_t* base = wcsrchr(path, L'\\');
    name = base ? base + 1 : path;
    const wchar_t* protectedProcesses[] = {
        L"explorer.exe", L"ApplicationFrameHost.exe", L"StartMenuExperienceHost.exe",
        L"ShellExperienceHost.exe", L"SearchHost.exe", L"TextInputHost.exe",
        L"LockApp.exe", L"sihost.exe", L"dwm.exe", L"ctfmon.exe", L"RuntimeBroker.exe"
    };
    for (const wchar_t* protectedName : protectedProcesses) if (_wcsicmp(name.c_str(), protectedName) == 0) return false;
    return true;
}

BOOL CALLBACK CollectForceQuitWindows(HWND hwnd, LPARAM) {
    if (!IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
    if (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    DWORD processId = 0; GetWindowThreadProcessId(hwnd, &processId);
    if (!processId || processId == GetCurrentProcessId()) return TRUE;
    wchar_t title[512]{};
    if (!GetWindowTextW(hwnd, title, _countof(title)) || !title[0]) return TRUE;
    wchar_t className[128]{}; GetClassNameW(hwnd, className, _countof(className));
    if (wcscmp(className, L"Progman") == 0 || wcscmp(className, L"Shell_TrayWnd") == 0 || wcscmp(className, L"WorkerW") == 0) return TRUE;
    if (std::find_if(g_forceQuitEntries.begin(), g_forceQuitEntries.end(), [processId](const ForceQuitEntry& item) { return item.processId == processId; }) != g_forceQuitEntries.end()) return TRUE;
    std::wstring processName;
    if (!ForceQuitProcessName(processId, processName)) return TRUE;
    g_forceQuitEntries.push_back({ hwnd, processId, processName, title });
    return g_forceQuitEntries.size() < 64;
}

int ForceQuitMaxScroll() { return max(0, static_cast<int>(g_forceQuitEntries.size()) - 8); }

void RefreshForceQuitEntries() {
    HWND selectedWindow = g_forceQuitSelected >= 0 && g_forceQuitSelected < static_cast<int>(g_forceQuitEntries.size())
        ? g_forceQuitEntries[g_forceQuitSelected].hwnd : nullptr;
    g_forceQuitEntries.clear();
    EnumWindows(CollectForceQuitWindows, 0);
    std::sort(g_forceQuitEntries.begin(), g_forceQuitEntries.end(), [](const ForceQuitEntry& left, const ForceQuitEntry& right) {
        return _wcsicmp(left.title.c_str(), right.title.c_str()) < 0;
    });
    g_forceQuitSelected = -1;
    for (int i = 0; i < static_cast<int>(g_forceQuitEntries.size()); ++i)
        if (g_forceQuitEntries[i].hwnd == selectedWindow) { g_forceQuitSelected = i; break; }
    g_forceQuitScroll = min(g_forceQuitScroll, ForceQuitMaxScroll());
    g_forceQuitHover = -1;
    if (g_forceQuitWindow) InvalidateRect(g_forceQuitWindow, nullptr, FALSE);
}

RECT ForceQuitRow(int visibleIndex) {
    const int top = 82 + visibleIndex * 42;
    return RECT{ 20, top, FORCEQUIT_WIDTH - 20, top + 36 };
}

RECT ForceQuitCloseButton() { return RECT{ 22, FORCEQUIT_HEIGHT - 82, 250, FORCEQUIT_HEIGHT - 38 }; }
RECT ForceQuitEndButton() { return RECT{ 270, FORCEQUIT_HEIGHT - 82, FORCEQUIT_WIDTH - 22, FORCEQUIT_HEIGHT - 38 }; }

void PaintForceQuit(HDC target) {
    RECT client{ 0, 0, FORCEQUIT_WIDTH, FORCEQUIT_HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT heading{ 24, 16, FORCEQUIT_WIDTH - 52, 49 };
    Label(buffer, L"Force Quit Applications", heading, 20, Colors().text, FW_SEMIBOLD);
    RECT close{ FORCEQUIT_WIDTH - 42, 14, FORCEQUIT_WIDTH - 14, 42 };
    CenterLabel(buffer, L"×", close, 22, Colors().secondary);
    RECT caption{ 26, 48, FORCEQUIT_WIDTH - 24, 72 };
    Label(buffer, L"Visible apps running as your Windows account", caption, 12, Colors().secondary);
    const int first = g_forceQuitScroll;
    const int last = min(static_cast<int>(g_forceQuitEntries.size()), first + 8);
    if (g_forceQuitEntries.empty()) {
        RECT empty{ 26, 100, FORCEQUIT_WIDTH - 24, 150 };
        Label(buffer, L"No eligible apps are open", empty, 14, Colors().secondary);
    }
    for (int index = first; index < last; ++index) {
        const int visible = index - first;
        const ForceQuitEntry& entry = g_forceQuitEntries[index];
        RECT row = ForceQuitRow(visible);
        const bool selected = index == g_forceQuitSelected;
        Rounded(buffer, row, 9, selected ? Colors().accent : g_forceQuitHover == index ? Colors().hover : Colors().card);
        RECT app{ row.left + 12, row.top + 2, row.right - 10, row.top + 18 };
        RECT title{ row.left + 12, row.top + 18, row.right - 10, row.bottom - 2 };
        Label(buffer, entry.processName.c_str(), app, 10, selected ? Colors().text : Colors().secondary, FW_MEDIUM);
        Label(buffer, entry.title.c_str(), title, 12, Colors().text, FW_SEMIBOLD);
    }
    RECT quit = ForceQuitCloseButton(), force = ForceQuitEndButton();
    Rounded(buffer, quit, 10, g_forceQuitSelected >= 0 ? Colors().card : Colors().hover);
    Rounded(buffer, force, 10, g_forceQuitSelected >= 0 ? RGB(200, 61, 68) : Colors().hover);
    CenterLabel(buffer, L"Close normally", quit, 13, Colors().text, FW_SEMIBOLD);
    CenterLabel(buffer, L"Force Quit", force, 13, Colors().text, FW_SEMIBOLD);
    RECT footer{ 22, FORCEQUIT_HEIGHT - 30, FORCEQUIT_WIDTH - 22, FORCEQUIT_HEIGHT - 8 };
    Label(buffer, L"Force Quit can discard unsaved work  ·  Esc to close", footer, 10, Colors().secondary);
    BitBlt(target, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

void CloseSelectedForceQuitApp() {
    if (g_forceQuitSelected < 0 || g_forceQuitSelected >= static_cast<int>(g_forceQuitEntries.size())) return;
    const ForceQuitEntry entry = g_forceQuitEntries[g_forceQuitSelected];
    if (IsWindow(entry.hwnd)) PostMessageW(entry.hwnd, WM_CLOSE, 0, 0);
    SetTimer(g_forceQuitWindow, 2, 450, nullptr);
}

void EndSelectedForceQuitApp() {
    if (g_forceQuitSelected < 0 || g_forceQuitSelected >= static_cast<int>(g_forceQuitEntries.size())) return;
    const ForceQuitEntry entry = g_forceQuitEntries[g_forceQuitSelected];
    std::wstring prompt = L"Force quit " + entry.processName + L"? Unsaved work may be lost.";
    if (MessageBoxW(g_forceQuitWindow, prompt.c_str(), L"Confirm Force Quit", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) return;
    DWORD currentProcessId = 0;
    GetWindowThreadProcessId(entry.hwnd, &currentProcessId);
    if (currentProcessId != entry.processId || !IsCurrentUserProcess(entry.processId)) { RefreshForceQuitEntries(); return; }
    HANDLE process = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE, FALSE, entry.processId);
    if (!process || !TerminateProcess(process, 1)) {
        if (process) CloseHandle(process);
        MessageBoxW(g_forceQuitWindow, L"Windows could not stop this app. It may have exited already or require administrator access.", L"MacosSur", MB_OK | MB_ICONERROR);
        RefreshForceQuitEntries();
        return;
    }
    WaitForSingleObject(process, 1200);
    CloseHandle(process);
    RefreshForceQuitEntries();
}

LRESULT CALLBACK ForceQuitProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: SetTimer(window, 1, 2000, nullptr); RefreshForceQuitEntries(); return 0;
    case WM_TIMER:
        if (wParam == 1) RefreshForceQuitEntries();
        else if (wParam == 2) { KillTimer(window, 2); RefreshForceQuitEntries(); }
        return 0;
    case WM_MOUSEMOVE: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) }; int hover = -1;
        for (int visible = 0; visible < 8; ++visible) {
            const int index = g_forceQuitScroll + visible;
            if (index >= static_cast<int>(g_forceQuitEntries.size())) break;
            RECT row = ForceQuitRow(visible);
            if (PtInRect(&row, point)) hover = index;
        }
        if (hover != g_forceQuitHover) { g_forceQuitHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        const int next = max(0, min(ForceQuitMaxScroll(), g_forceQuitScroll + (GET_WHEEL_DELTA_WPARAM(wParam) < 0 ? 2 : -2)));
        if (next != g_forceQuitScroll) { g_forceQuitScroll = next; g_forceQuitHover = -1; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        RECT close{ FORCEQUIT_WIDTH - 42, 14, FORCEQUIT_WIDTH - 14, 42 };
        if (PtInRect(&close, point)) { ShowWindow(window, SW_HIDE); return 0; }
        for (int visible = 0; visible < 8; ++visible) {
            const int index = g_forceQuitScroll + visible;
            if (index >= static_cast<int>(g_forceQuitEntries.size())) break;
            RECT row = ForceQuitRow(visible);
            if (PtInRect(&row, point)) { g_forceQuitSelected = index; InvalidateRect(window, nullptr, FALSE); return 0; }
        }
        RECT closeButton = ForceQuitCloseButton(), forceButton = ForceQuitEndButton();
        if (PtInRect(&closeButton, point)) CloseSelectedForceQuitApp();
        else if (PtInRect(&forceButton, point)) EndSelectedForceQuitApp();
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE);
        else if (wParam == VK_UP && g_forceQuitSelected > 0) { --g_forceQuitSelected; if (g_forceQuitSelected < g_forceQuitScroll) g_forceQuitScroll = g_forceQuitSelected; InvalidateRect(window, nullptr, FALSE); }
        else if (wParam == VK_DOWN && g_forceQuitSelected + 1 < static_cast<int>(g_forceQuitEntries.size())) { ++g_forceQuitSelected; if (g_forceQuitSelected >= g_forceQuitScroll + 8) ++g_forceQuitScroll; InvalidateRect(window, nullptr, FALSE); }
        else if (wParam == VK_RETURN) CloseSelectedForceQuitApp();
        return 0;
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintForceQuit(dc); EndPaint(window, &ps); return 0; }
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY: KillTimer(window, 1); KillTimer(window, 2); g_forceQuitWindow = nullptr; g_forceQuitEntries.clear(); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenForceQuit() {
    RefreshForceQuitEntries();
    if (!g_forceQuitWindow || !IsWindow(g_forceQuitWindow)) {
        HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
        const int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - FORCEQUIT_WIDTH) / 2;
        const int y = info.rcMonitor.top + ((info.rcMonitor.bottom - info.rcMonitor.top) - FORCEQUIT_HEIGHT) / 2;
        g_forceQuitWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, FORCEQUIT_CLASS_NAME,
            L"MacosSur Force Quit", WS_POPUP, x, y, FORCEQUIT_WIDTH, FORCEQUIT_HEIGHT,
            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (g_forceQuitWindow) SetWindowRgn(g_forceQuitWindow, CreateRoundRectRgn(0, 0, FORCEQUIT_WIDTH + 1, FORCEQUIT_HEIGHT + 1, 18, 18), TRUE);
    }
    if (g_forceQuitWindow) {
        SetLayeredWindowAttributes(g_forceQuitWindow, 0, Colors().opacity, LWA_ALPHA);
        RefreshForceQuitEntries(); InvalidateRect(g_forceQuitWindow, nullptr, TRUE);
        ShowWindow(g_forceQuitWindow, SW_SHOWNORMAL); SetForegroundWindow(g_forceQuitWindow);
    }
}

ULONGLONG ActivityFileTimeValue(const FILETIME& time) {
    ULARGE_INTEGER value{}; value.LowPart = time.dwLowDateTime; value.HighPart = time.dwHighDateTime;
    return value.QuadPart;
}

void RefreshActivityEntries() {
    FILETIME idle{}, kernel{}, user{};
    ULONGLONG systemDelta = 0;
    if (GetSystemTimes(&idle, &kernel, &user)) {
        const ULONGLONG systemTime = ActivityFileTimeValue(kernel) + ActivityFileTimeValue(user);
        if (g_activitySystemTime && systemTime > g_activitySystemTime) systemDelta = systemTime - g_activitySystemTime;
        g_activitySystemTime = systemTime;
    }
    std::vector<ActivityCpuSample> samples;
    std::vector<ActivityEntry> entries;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W processEntry{}; processEntry.dwSize = sizeof(processEntry);
        if (Process32FirstW(snapshot, &processEntry)) do {
            HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, processEntry.th32ProcessID);
            if (!process) continue;
            FILETIME created{}, exited{}, processKernel{}, processUser{};
            double cpu = 0.0;
            if (GetProcessTimes(process, &created, &exited, &processKernel, &processUser)) {
                const ULONGLONG processTime = ActivityFileTimeValue(processKernel) + ActivityFileTimeValue(processUser);
                samples.push_back({ processEntry.th32ProcessID, processTime });
                const auto previous = std::find_if(g_activitySamples.begin(), g_activitySamples.end(), [&](const ActivityCpuSample& sample) { return sample.processId == processEntry.th32ProcessID; });
                if (systemDelta && previous != g_activitySamples.end() && processTime >= previous->processorTime)
                    cpu = min(100.0, (static_cast<double>(processTime - previous->processorTime) * 100.0) / static_cast<double>(systemDelta));
            }
            PROCESS_MEMORY_COUNTERS_EX memory{}; memory.cb = sizeof(memory);
            SIZE_T workingSet = GetProcessMemoryInfo(process, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)) ? memory.WorkingSetSize : 0;
            CloseHandle(process);
            entries.push_back({ processEntry.th32ProcessID, processEntry.szExeFile, cpu, workingSet });
        } while (Process32NextW(snapshot, &processEntry));
        CloseHandle(snapshot);
    }
    g_activitySamples = std::move(samples);
    std::sort(entries.begin(), entries.end(), [](const ActivityEntry& a, const ActivityEntry& b) {
        if (a.cpu != b.cpu) return a.cpu > b.cpu;
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    g_activityEntries = std::move(entries);
    g_activityScroll = min(g_activityScroll, max(0, static_cast<int>(g_activityEntries.size()) - 11));
    if (g_activityWindow) InvalidateRect(g_activityWindow, nullptr, FALSE);
}

RECT ActivityRow(int visibleIndex) {
    const int top = 108 + visibleIndex * 36;
    return RECT{ 20, top, ACTIVITY_WIDTH - 20, top + 32 };
}

void PaintActivityMonitor(HDC target) {
    RECT client{ 0, 0, ACTIVITY_WIDTH, ACTIVITY_HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, client.right, client.bottom);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT heading{ 24, 16, ACTIVITY_WIDTH - 52, 49 };
    Label(buffer, L"Activity Monitor", heading, 22, Colors().text, FW_SEMIBOLD);
    RECT close{ ACTIVITY_WIDTH - 42, 14, ACTIVITY_WIDTH - 14, 42 };
    CenterLabel(buffer, L"×", close, 22, Colors().secondary);
    RECT caption{ 26, 48, ACTIVITY_WIDTH - 24, 72 };
    Label(buffer, L"CPU and memory · refreshes every 2 seconds · F5 to refresh", caption, 12, Colors().secondary);
    Label(buffer, L"Process", RECT{ 28, 82, 410, 104 }, 10, Colors().secondary, FW_SEMIBOLD);
    Label(buffer, L"PID", RECT{ 416, 82, 470, 104 }, 10, Colors().secondary, FW_SEMIBOLD);
    Label(buffer, L"CPU", RECT{ 478, 82, 560, 104 }, 10, Colors().secondary, FW_SEMIBOLD);
    Label(buffer, L"Memory", RECT{ 566, 82, 676, 104 }, 10, Colors().secondary, FW_SEMIBOLD);
    const int last = min(static_cast<int>(g_activityEntries.size()), g_activityScroll + 11);
    for (int index = g_activityScroll; index < last; ++index) {
        const int visible = index - g_activityScroll;
        const ActivityEntry& entry = g_activityEntries[index];
        RECT row = ActivityRow(visible);
        if (visible % 2 == 1) Rounded(buffer, row, 6, Colors().card);
        wchar_t pid[24]{}, cpu[24]{}, memory[32]{};
        swprintf_s(pid, L"%u", entry.processId);
        swprintf_s(cpu, L"%.1f%%", entry.cpu);
        if (entry.workingSet >= 1024 * 1024) swprintf_s(memory, L"%.0f MB", static_cast<double>(entry.workingSet) / (1024.0 * 1024.0));
        else swprintf_s(memory, L"%.0f KB", static_cast<double>(entry.workingSet) / 1024.0);
        Label(buffer, entry.name.c_str(), RECT{ 30, row.top + 1, 408, row.bottom - 1 }, 12, Colors().text, FW_MEDIUM);
        Label(buffer, pid, RECT{ 416, row.top + 1, 470, row.bottom - 1 }, 11, Colors().secondary);
        Label(buffer, cpu, RECT{ 478, row.top + 1, 560, row.bottom - 1 }, 11, Colors().text);
        Label(buffer, memory, RECT{ 566, row.top + 1, 674, row.bottom - 1 }, 11, Colors().text);
    }
    wchar_t count[64]{}; swprintf_s(count, L"%u processes available to MacosSur", static_cast<unsigned>(g_activityEntries.size()));
    Label(buffer, count, RECT{ 24, ACTIVITY_HEIGHT - 44, 420, ACTIVITY_HEIGHT - 18 }, 10, Colors().secondary);
    RECT taskManager{ ACTIVITY_WIDTH - 204, ACTIVITY_HEIGHT - 54, ACTIVITY_WIDTH - 20, ACTIVITY_HEIGHT - 18 };
    Rounded(buffer, taskManager, 9, Colors().card); CenterLabel(buffer, L"Open Task Manager", taskManager, 11, Colors().text, FW_SEMIBOLD);
    BitBlt(target, 0, 0, client.right, client.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

LRESULT CALLBACK ActivityMonitorProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: SetTimer(window, 1, 2000, nullptr); RefreshActivityEntries(); return 0;
    case WM_TIMER: RefreshActivityEntries(); return 0;
    case WM_MOUSEWHEEL: {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        g_activityScroll = max(0, min(max(0, static_cast<int>(g_activityEntries.size()) - 11), g_activityScroll + (delta < 0 ? 3 : -3)));
        InvalidateRect(window, nullptr, FALSE); return 0;
    }
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        RECT close{ ACTIVITY_WIDTH - 42, 14, ACTIVITY_WIDTH - 14, 42 };
        RECT taskManager{ ACTIVITY_WIDTH - 204, ACTIVITY_HEIGHT - 54, ACTIVITY_WIDTH - 20, ACTIVITY_HEIGHT - 18 };
        if (PtInRect(&close, point)) ShowWindow(window, SW_HIDE);
        else if (PtInRect(&taskManager, point)) ShellExecuteW(nullptr, L"open", L"taskmgr.exe", nullptr, nullptr, SW_SHOWNORMAL);
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE);
        else if (wParam == VK_F5) RefreshActivityEntries();
        return 0;
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintActivityMonitor(dc); EndPaint(window, &ps); return 0; }
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY: KillTimer(window, 1); g_activityWindow = nullptr; g_activityEntries.clear(); g_activitySamples.clear(); g_activitySystemTime = 0; return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenActivityMonitor() {
    RefreshActivityEntries();
    if (!g_activityWindow || !IsWindow(g_activityWindow)) {
        HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
        const int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - ACTIVITY_WIDTH) / 2;
        const int y = info.rcMonitor.top + ((info.rcMonitor.bottom - info.rcMonitor.top) - ACTIVITY_HEIGHT) / 2;
        g_activityWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, ACTIVITY_CLASS_NAME,
            L"MacosSur Activity Monitor", WS_POPUP, x, y, ACTIVITY_WIDTH, ACTIVITY_HEIGHT,
            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (g_activityWindow) SetWindowRgn(g_activityWindow, CreateRoundRectRgn(0, 0, ACTIVITY_WIDTH + 1, ACTIVITY_HEIGHT + 1, 18, 18), TRUE);
    }
    if (g_activityWindow) {
        SetLayeredWindowAttributes(g_activityWindow, 0, Colors().opacity, LWA_ALPHA);
        RefreshActivityEntries(); InvalidateRect(g_activityWindow, nullptr, TRUE);
        ShowWindow(g_activityWindow, SW_SHOWNORMAL); SetForegroundWindow(g_activityWindow);
    }
}

std::wstring FinderKnownPath(const KNOWNFOLDERID& id) {
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(id, KF_FLAG_DEFAULT, nullptr, &path))) return {};
    std::wstring result(path); CoTaskMemFree(path); return result;
}

std::wstring FinderKindKey(const FinderEntry& entry) {
    if (entry.directory) return L"folder";
    const size_t dot = entry.name.find_last_of(L'.');
    return dot == std::wstring::npos ? L"file" : Lower(entry.name.substr(dot + 1));
}

void SortFinderEntries() {
    std::sort(g_finderEntries.begin(), g_finderEntries.end(), [](const FinderEntry& a, const FinderEntry& b) {
        if (a.directory != b.directory) return a.directory;
        int comparison = 0;
        if (g_finderSortColumn == 1) {
            const std::wstring kindA = FinderKindKey(a), kindB = FinderKindKey(b);
            comparison = _wcsicmp(kindA.c_str(), kindB.c_str());
        }
        else if (g_finderSortColumn == 2) {
            comparison = a.size < b.size ? -1 : a.size > b.size ? 1 : 0;
        }
        if (comparison == 0) comparison = _wcsicmp(a.name.c_str(), b.name.c_str());
        return g_finderSortAscending ? comparison < 0 : comparison > 0;
    });
}

void SetFinderSortColumn(int column) {
    if (column == g_finderSortColumn) g_finderSortAscending = !g_finderSortAscending;
    else { g_finderSortColumn = column; g_finderSortAscending = true; }
    SavePreference(L"Finder", L"SortColumn", g_finderSortColumn);
    SavePreference(L"Finder", L"SortAscending", g_finderSortAscending ? 1 : 0);
    SortFinderEntries(); g_finderScroll = 0;
    if (g_finderWindow) InvalidateRect(g_finderWindow, nullptr, TRUE);
}

void NavigateFinder(const std::wstring& path, bool addHistory = true) {
    DWORD attributes = GetFileAttributesW(path.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) return;
    if (addHistory) {
        if (g_finderHistoryIndex + 1 < static_cast<int>(g_finderHistory.size())) g_finderHistory.resize(g_finderHistoryIndex + 1);
        g_finderHistory.push_back(path); g_finderHistoryIndex = static_cast<int>(g_finderHistory.size()) - 1;
    }
    g_finderPath = path; g_finderScroll = 0; g_finderSelected = -1;
    if (g_finderAddress) SetWindowTextW(g_finderAddress, path.c_str());
    g_finderEntries.clear();
    std::wstring pattern = path;
    if (pattern.back() != L'\\') pattern += L'\\';
    pattern += L'*';
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &data);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0) continue;
            const bool directory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) continue;
            ULONGLONG size = (static_cast<ULONGLONG>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
            g_finderEntries.push_back({ data.cFileName, path + (path.back() == L'\\' ? L"" : L"\\") + data.cFileName, directory, size, data.ftLastWriteTime });
        } while (FindNextFileW(find, &data));
        FindClose(find);
    }
    SortFinderEntries();
    if (g_finderWindow) InvalidateRect(g_finderWindow, nullptr, TRUE);
}

std::wstring FinderSizeText(ULONGLONG size) {
    wchar_t text[48]{};
    if (size < 1024) swprintf_s(text, L"%llu B", size);
    else if (size < 1024ULL * 1024) swprintf_s(text, L"%.1f KB", size / 1024.0);
    else if (size < 1024ULL * 1024 * 1024) swprintf_s(text, L"%.1f MB", size / (1024.0 * 1024.0));
    else swprintf_s(text, L"%.1f GB", size / (1024.0 * 1024.0 * 1024.0));
    return text;
}

RECT FinderRowRect(int index) {
    const int row = index - g_finderScroll;
    const int top = 104 + row * 34;
    return RECT{ 210, top, FINDER_WIDTH - 18, top + 32 };
}

void PaintFinder(HDC target) {
    RECT client{ 0, 0, FINDER_WIDTH, FINDER_HEIGHT };
    HDC buffer = CreateCompatibleDC(target);
    HBITMAP bitmap = CreateCompatibleBitmap(target, FINDER_WIDTH, FINDER_HEIGHT);
    HGDIOBJ oldBitmap = SelectObject(buffer, bitmap);
    HBRUSH bg = CreateSolidBrush(Colors().bg); FillRect(buffer, &client, bg); DeleteObject(bg);
    RECT title{ 24, 14, FINDER_WIDTH - 62, 44 };
    Label(buffer, L"Finder", title, 20, Colors().text, FW_SEMIBOLD);
    RECT close{ FINDER_WIDTH - 46, 10, FINDER_WIDTH - 16, 42 };
    CenterLabel(buffer, L"×", close, 22, Colors().secondary);
    RECT back{ 18, 52, 56, 86 }; Rounded(buffer, back, 9, Colors().card); CenterLabel(buffer, L"‹", back, 24, Colors().text);
    RECT up{ 62, 52, 100, 86 }; Rounded(buffer, up, 9, Colors().card); CenterLabel(buffer, L"↑", up, 18, Colors().text);
    RECT newFolder{ 104, 52, 202, 86 }; Rounded(buffer, newFolder, 9, Colors().card); CenterLabel(buffer, L"+ New Folder", newFolder, 11, Colors().text, FW_SEMIBOLD);
    RECT sidebar{ 12, 96, 190, FINDER_HEIGHT - 42 }; Rounded(buffer, sidebar, 12, Colors().card);
    const wchar_t* locations[] = { L"Home", L"Desktop", L"Documents", L"Downloads", L"Pictures", L"Music" };
    const KNOWNFOLDERID* ids[] = { &FOLDERID_Profile, &FOLDERID_Desktop, &FOLDERID_Documents, &FOLDERID_Downloads, &FOLDERID_Pictures, &FOLDERID_Music };
    for (int i = 0; i < 6; ++i) {
        RECT item{ 20, 108 + i * 40, 182, 142 + i * 40 };
        if (g_finderHover == -i - 2) Rounded(buffer, item, 8, Colors().hover);
        RECT icon{ item.left + 8, item.top + 7, item.left + 28, item.top + 27 };
        Rounded(buffer, icon, 6, Colors().accent);
        RECT label{ item.left + 36, item.top, item.right - 6, item.bottom };
        Label(buffer, locations[i], label, 12, Colors().text, i == 0 ? FW_SEMIBOLD : FW_NORMAL);
        (void)ids;
    }
    RECT header{ 212, 91, FINDER_WIDTH - 18, 102 };
    SetBkMode(buffer, TRANSPARENT); SetTextColor(buffer, Colors().secondary);
    const wchar_t* order = g_finderSortAscending ? L" ↑" : L" ↓";
    const std::wstring nameLabel = std::wstring(L"Name") + (g_finderSortColumn == 0 ? order : L"");
    const std::wstring kindLabel = std::wstring(L"Kind") + (g_finderSortColumn == 1 ? order : L"");
    const std::wstring sizeLabel = std::wstring(L"Size") + (g_finderSortColumn == 2 ? order : L"");
    RECT nameHead{ 232, 88, 590, 104 }; Label(buffer, nameLabel.c_str(), nameHead, 10, Colors().secondary, FW_SEMIBOLD);
    RECT typeHead{ 596, 88, 710, 104 }; Label(buffer, kindLabel.c_str(), typeHead, 10, Colors().secondary, FW_SEMIBOLD);
    RECT sizeHead{ 716, 88, 830, 104 }; Label(buffer, sizeLabel.c_str(), sizeHead, 10, Colors().secondary, FW_SEMIBOLD);
    (void)header;
    const int visibleRows = (FINDER_HEIGHT - 160) / 34;
    if (g_finderEntries.empty()) {
        RECT empty{ 224, 130, FINDER_WIDTH - 20, 165 };
        Label(buffer, L"This folder is empty", empty, 14, Colors().secondary);
    }
    for (int row = 0; row < visibleRows && g_finderScroll + row < static_cast<int>(g_finderEntries.size()); ++row) {
        int index = g_finderScroll + row;
        const FinderEntry& entry = g_finderEntries[index];
        RECT rect = FinderRowRect(index);
        if (g_finderSelected == index) Rounded(buffer, rect, 8, Colors().accent);
        else if (g_finderHover == index) Rounded(buffer, rect, 8, Colors().hover);
        RECT icon{ rect.left + 7, rect.top + 5, rect.left + 27, rect.top + 25 };
        Rounded(buffer, icon, 5, entry.directory ? RGB(238, 187, 88) : RGB(115, 163, 211));
        RECT name{ rect.left + 36, rect.top, 584, rect.bottom };
        Label(buffer, entry.name.c_str(), name, 12, Colors().text, entry.directory ? FW_SEMIBOLD : FW_NORMAL);
        RECT kind{ 596, rect.top, 710, rect.bottom };
        Label(buffer, entry.directory ? L"Folder" : L"File", kind, 11, Colors().secondary);
        RECT size{ 716, rect.top, 830, rect.bottom };
        std::wstring sizeText = entry.directory ? L"—" : FinderSizeText(entry.size);
        Label(buffer, sizeText.c_str(), size, 11, Colors().secondary);
    }
    RECT footer{ 22, FINDER_HEIGHT - 30, FINDER_WIDTH - 20, FINDER_HEIGHT - 8 };
    wchar_t count[64]{}; swprintf_s(count, L"%u items", static_cast<unsigned>(g_finderEntries.size()));
    Label(buffer, count, footer, 11, Colors().secondary);
    BitBlt(target, 0, 0, FINDER_WIDTH, FINDER_HEIGHT, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, oldBitmap); DeleteObject(bitmap); DeleteDC(buffer);
}

void FinderGoUp() {
    if (g_finderPath.empty()) return;
    std::wstring parent = g_finderPath;
    while (parent.size() > 3 && parent.back() == L'\\') parent.pop_back();
    size_t slash = parent.find_last_of(L'\\');
    if (slash != std::wstring::npos && slash > 2) NavigateFinder(parent.substr(0, slash));
}

void FinderOpenEntry(int index) {
    if (index < 0 || index >= static_cast<int>(g_finderEntries.size())) return;
    const FinderEntry entry = g_finderEntries[index];
    if (entry.directory) NavigateFinder(entry.path);
    else ShellExecuteW(nullptr, L"open", entry.path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void FinderMoveEntryToTrash(HWND window, int index) {
    if (index < 0 || index >= static_cast<int>(g_finderEntries.size())) return;
    const std::wstring path = g_finderEntries[index].path;
    std::vector<wchar_t> from(path.begin(), path.end()); from.push_back(L'\0'); from.push_back(L'\0');
    SHFILEOPSTRUCTW operation{};
    operation.hwnd = window; operation.wFunc = FO_DELETE; operation.pFrom = from.data();
    operation.fFlags = FOF_ALLOWUNDO | FOF_WANTNUKEWARNING;
    if (SHFileOperationW(&operation) == 0 && !operation.fAnyOperationsAborted) NavigateFinder(g_finderPath, false);
}

bool FinderCopyItemToClipboard(int index, bool cut) {
    if (index < 0 || index >= static_cast<int>(g_finderEntries.size())) return false;
    const std::wstring& path = g_finderEntries[index].path;
    const size_t charCount = path.size() + 2;
    const SIZE_T byteCount = sizeof(DROPFILES) + charCount * sizeof(wchar_t);
    HGLOBAL files = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, byteCount);
    if (!files) return false;
    DROPFILES* drop = static_cast<DROPFILES*>(GlobalLock(files));
    if (!drop) { GlobalFree(files); return false; }
    drop->pFiles = sizeof(DROPFILES); drop->fWide = TRUE;
    wchar_t* pathData = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(drop) + sizeof(DROPFILES));
    memcpy(pathData, path.c_str(), (path.size() + 1) * sizeof(wchar_t));
    GlobalUnlock(files);
    if (!OpenClipboard(g_window)) { GlobalFree(files); return false; }
    EmptyClipboard();
    const bool transferred = SetClipboardData(CF_HDROP, files) != nullptr;
    if (!transferred) GlobalFree(files);
    else {
        const UINT effectFormat = RegisterClipboardFormatW(L"Preferred DropEffect");
        HGLOBAL effectMemory = GlobalAlloc(GMEM_MOVEABLE, sizeof(DWORD));
        if (effectMemory) {
            DWORD* effect = effectFormat ? static_cast<DWORD*>(GlobalLock(effectMemory)) : nullptr;
            if (effect) { *effect = cut ? 2u : 1u; GlobalUnlock(effectMemory); SetClipboardData(effectFormat, effectMemory); }
            else GlobalFree(effectMemory);
        }
    }
    CloseClipboard();
    return transferred;
}

void FinderPasteClipboard(HWND window) {
    if (g_finderPath.empty() || !OpenClipboard(g_window)) return;
    HDROP drop = static_cast<HDROP>(GetClipboardData(CF_HDROP));
    if (!drop) { CloseClipboard(); return; }
    const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
    std::vector<std::wstring> paths; paths.reserve(count);
    for (UINT i = 0; i < count; ++i) {
        const UINT length = DragQueryFileW(drop, i, nullptr, 0);
        std::wstring path(static_cast<size_t>(length) + 1, L'\0');
        DragQueryFileW(drop, i, &path[0], length + 1); path.resize(length);
        paths.push_back(std::move(path));
    }
    DWORD effect = 1u;
    const UINT effectFormat = RegisterClipboardFormatW(L"Preferred DropEffect");
    if (effectFormat) if (HGLOBAL data = static_cast<HGLOBAL>(GetClipboardData(effectFormat))) {
        if (DWORD* value = static_cast<DWORD*>(GlobalLock(data))) { effect = *value; GlobalUnlock(data); }
    }
    CloseClipboard();
    if (paths.empty()) return;
    std::vector<wchar_t> from;
    for (const std::wstring& path : paths) { from.insert(from.end(), path.begin(), path.end()); from.push_back(L'\0'); }
    from.push_back(L'\0');
    std::vector<wchar_t> to(g_finderPath.begin(), g_finderPath.end()); to.push_back(L'\0'); to.push_back(L'\0');
    SHFILEOPSTRUCTW operation{};
    operation.hwnd = window; operation.wFunc = (effect & 2u) ? FO_MOVE : FO_COPY;
    operation.pFrom = from.data(); operation.pTo = to.data(); operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMMKDIR;
    if (SHFileOperationW(&operation) == 0 && !operation.fAnyOperationsAborted) {
        if (effect & 2u) {
            if (OpenClipboard(g_window)) { if (GetClipboardData(CF_HDROP) == drop) EmptyClipboard(); CloseClipboard(); }
        }
        NavigateFinder(g_finderPath, false);
    }
}

int FinderEntryAtPoint(POINT point) {
    const int visibleRows = (FINDER_HEIGHT - 160) / 34;
    if (point.x < 210 || point.x >= FINDER_WIDTH - 18 || point.y < 104 || point.y >= 104 + visibleRows * 34) return -1;
    const int index = (point.y - 104) / 34 + g_finderScroll;
    return index >= 0 && index < static_cast<int>(g_finderEntries.size()) ? index : -1;
}

void BeginFinderRename() {
    if (!g_finderAddress || g_finderSelected < 0 || g_finderSelected >= static_cast<int>(g_finderEntries.size())) return;
    g_finderRenaming = true;
    SetWindowTextW(g_finderAddress, g_finderEntries[g_finderSelected].name.c_str());
    SetFocus(g_finderAddress);
    SendMessageW(g_finderAddress, EM_SETSEL, 0, -1);
}

void CommitFinderRename(const std::wstring& name) {
    if (!g_finderRenaming || g_finderSelected < 0 || g_finderSelected >= static_cast<int>(g_finderEntries.size())) return;
    const FinderEntry entry = g_finderEntries[g_finderSelected];
    g_finderRenaming = false;
    if (name.empty() || name == L"." || name == L".." || name.find_first_of(L"<>:\"/\\|?*") != std::wstring::npos || name.back() == L'.' || name.back() == L' ') {
        MessageBoxW(g_finderWindow, L"Choose a valid file or folder name.", L"Rename", MB_OK | MB_ICONWARNING);
        SetWindowTextW(g_finderAddress, g_finderPath.c_str()); SetFocus(g_finderWindow); return;
    }
    const std::wstring destination = g_finderPath + (g_finderPath.back() == L'\\' ? L"" : L"\\") + name;
    if (_wcsicmp(destination.c_str(), entry.path.c_str()) == 0) {
        SetWindowTextW(g_finderAddress, g_finderPath.c_str()); SetFocus(g_finderWindow); return;
    }
    if (GetFileAttributesW(destination.c_str()) != INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(g_finderWindow, L"An item with that name already exists in this folder.", L"Rename", MB_OK | MB_ICONWARNING);
        SetWindowTextW(g_finderAddress, g_finderPath.c_str()); SetFocus(g_finderWindow); return;
    }
    if (!MoveFileW(entry.path.c_str(), destination.c_str())) {
        MessageBoxW(g_finderWindow, L"Windows could not rename this item. Check that it is not open and that you have permission to change it.", L"Rename", MB_OK | MB_ICONERROR);
    }
    NavigateFinder(g_finderPath, false);
    SetFocus(g_finderWindow);
}

void FinderCreateFolder() {
    if (g_finderPath.empty()) return;
    std::wstring name = L"New Folder";
    for (int suffix = 2; suffix < 1000; ++suffix) {
        const std::wstring path = g_finderPath + (g_finderPath.back() == L'\\' ? L"" : L"\\") + name;
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            if (!CreateDirectoryW(path.c_str(), nullptr)) {
                MessageBoxW(g_finderWindow, L"Windows could not create a folder here.", L"New Folder", MB_OK | MB_ICONERROR);
                return;
            }
            NavigateFinder(g_finderPath, false);
            for (int i = 0; i < static_cast<int>(g_finderEntries.size()); ++i) if (g_finderEntries[i].name == name) { g_finderSelected = i; break; }
            InvalidateRect(g_finderWindow, nullptr, FALSE);
            BeginFinderRename();
            return;
        }
        wchar_t text[32]{}; swprintf_s(text, L"New Folder (%d)", suffix); name = text;
    }
}

void ShowFinderContextMenu(HWND window, int index, POINT clientPoint) {
    if (index < 0 || index >= static_cast<int>(g_finderEntries.size())) return;
    g_finderSelected = index; InvalidateRect(window, nullptr, FALSE);
    const FinderEntry entry = g_finderEntries[index];
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, entry.directory ? L"Open folder" : L"Open");
    if (!entry.directory) AppendMenuW(menu, MF_STRING, 2, L"Quick Look");
    AppendMenuW(menu, MF_STRING, 3, L"Copy Path");
    AppendMenuW(menu, MF_STRING, 4, L"Copy Item");
    AppendMenuW(menu, MF_STRING, 5, L"Cut Item");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 6, L"Rename");
    AppendMenuW(menu, MF_STRING, 7, L"Move to Recycle Bin");
    AppendMenuW(menu, MF_STRING, 8, L"Properties");
    ClientToScreen(window, &clientPoint);
    SetForegroundWindow(window);
    const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, clientPoint.x, clientPoint.y, 0, window, nullptr);
    DestroyMenu(menu);
    if (command == 1) FinderOpenEntry(index);
    else if (command == 2 && !entry.directory) OpenQuickLookForPath(entry.path);
    else if (command == 3) SetClipboardText(entry.path);
    else if (command == 4) FinderCopyItemToClipboard(index, false);
    else if (command == 5) FinderCopyItemToClipboard(index, true);
    else if (command == 6) BeginFinderRename();
    else if (command == 7) FinderMoveEntryToTrash(window, index);
    else if (command == 8) ShellExecuteW(nullptr, L"properties", entry.path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

LRESULT CALLBACK FinderEditProc(HWND edit, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_KEYDOWN && (wParam == VK_RETURN || wParam == VK_ESCAPE)) {
        SendMessageW(GetParent(edit), WM_APP + 3, wParam, 0); return 0;
    }
    return CallWindowProcW(g_finderEditOriginalProc, edit, message, wParam, lParam);
}

LRESULT CALLBACK FinderProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: {
        g_finderAddress = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
            214, 54, FINDER_WIDTH - 236, 30, window, reinterpret_cast<HMENU>(1), GetModuleHandleW(nullptr), nullptr);
        HFONT font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable");
        SendMessageW(g_finderAddress, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        g_finderEditBrush = CreateSolidBrush(Colors().card);
        g_finderEditOriginalProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_finderAddress, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(FinderEditProc)));
        return 0;
    }
    case WM_MOUSEMOVE: {
        POINT p{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) }; int hover = -1;
        for (int i = 0; i < 6; ++i) { RECT item{ 20, 108 + i * 40, 182, 142 + i * 40 }; if (PtInRect(&item, p)) hover = -i - 2; }
        const int row = FinderEntryAtPoint(p);
        if (row >= 0) hover = row;
        if (hover != g_finderHover) { g_finderHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        const int direction = GET_WHEEL_DELTA_WPARAM(wParam) < 0 ? 1 : -1;
        const int visible = (FINDER_HEIGHT - 160) / 34;
        g_finderScroll = max(0, min(static_cast<int>(g_finderEntries.size()) - visible, g_finderScroll + direction * 3));
        InvalidateRect(window, nullptr, FALSE); return 0;
    }
    case WM_LBUTTONUP: {
        POINT p{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        if (p.y >= 88 && p.y < 104) {
            if (p.x >= 212 && p.x < 592) SetFinderSortColumn(0);
            else if (p.x >= 592 && p.x < 712) SetFinderSortColumn(1);
            else if (p.x >= 712 && p.x < 836) SetFinderSortColumn(2);
            return 0;
        }
        RECT close{ FINDER_WIDTH - 46, 10, FINDER_WIDTH - 16, 42 };
        RECT back{ 18, 52, 56, 86 }, up{ 62, 52, 100, 86 }, newFolder{ 104, 52, 202, 86 };
        if (PtInRect(&close, p)) { ShowWindow(window, SW_HIDE); return 0; }
        if (PtInRect(&back, p) && g_finderHistoryIndex > 0) { --g_finderHistoryIndex; NavigateFinder(g_finderHistory[g_finderHistoryIndex], false); return 0; }
        if (PtInRect(&up, p)) { FinderGoUp(); return 0; }
        if (PtInRect(&newFolder, p)) { FinderCreateFolder(); return 0; }
        for (int i = 0; i < 6; ++i) {
            RECT item{ 20, 108 + i * 40, 182, 142 + i * 40 };
            if (PtInRect(&item, p)) {
                const KNOWNFOLDERID* ids[] = { &FOLDERID_Profile, &FOLDERID_Desktop, &FOLDERID_Documents, &FOLDERID_Downloads, &FOLDERID_Pictures, &FOLDERID_Music };
                NavigateFinder(FinderKnownPath(*ids[i])); return 0;
            }
        }
        const int index = FinderEntryAtPoint(p);
        if (index >= 0) { g_finderSelected = index; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_RBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        const int index = FinderEntryAtPoint(point);
        if (index >= 0) ShowFinderContextMenu(window, index, point);
        return 0;
    }
    case WM_LBUTTONDBLCLK: {
        POINT p{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        const int index = FinderEntryAtPoint(p);
        if (index >= 0) FinderOpenEntry(index);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == 1 && HIWORD(wParam) == EN_KILLFOCUS) {
            g_finderRenaming = false; SetWindowTextW(g_finderAddress, g_finderPath.c_str());
        }
        return 0;
    case WM_APP + 3:
        if (wParam == VK_RETURN) {
            int length = GetWindowTextLengthW(g_finderAddress);
            std::wstring path(static_cast<size_t>(length) + 1, L'\0');
            GetWindowTextW(g_finderAddress, &path[0], length + 1); path.resize(length);
            if (g_finderRenaming) CommitFinderRename(path);
            else NavigateFinder(path);
        }
        else if (wParam == VK_ESCAPE) {
            g_finderRenaming = false; SetWindowTextW(g_finderAddress, g_finderPath.c_str()); SetFocus(window);
        }
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE);
        else if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'C') FinderCopyItemToClipboard(g_finderSelected, false);
        else if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'X') FinderCopyItemToClipboard(g_finderSelected, true);
        else if ((GetKeyState(VK_CONTROL) & 0x8000) && wParam == 'V') FinderPasteClipboard(window);
        else if (wParam == VK_F5) NavigateFinder(g_finderPath, false);
        else if (wParam == VK_BACK) FinderGoUp();
        else if (wParam == VK_F2) BeginFinderRename();
        else if (wParam == VK_UP || wParam == VK_DOWN) {
            if (!g_finderEntries.empty()) {
                if (g_finderSelected < 0) g_finderSelected = 0;
                else g_finderSelected = max(0, min(static_cast<int>(g_finderEntries.size()) - 1, g_finderSelected + (wParam == VK_DOWN ? 1 : -1)));
                const int visible = (FINDER_HEIGHT - 160) / 34;
                if (g_finderSelected < g_finderScroll) g_finderScroll = g_finderSelected;
                else if (g_finderSelected >= g_finderScroll + visible) g_finderScroll = g_finderSelected - visible + 1;
                InvalidateRect(window, nullptr, FALSE);
            }
        }
        else if (wParam == VK_RETURN && g_finderSelected >= 0) FinderOpenEntry(g_finderSelected);
        else if (wParam == VK_DELETE && g_finderSelected >= 0) FinderMoveEntryToTrash(window, g_finderSelected);
        else if (wParam == VK_SPACE && g_finderSelected >= 0 && g_finderSelected < static_cast<int>(g_finderEntries.size()) && !g_finderEntries[g_finderSelected].directory)
            OpenQuickLookForPath(g_finderEntries[g_finderSelected].path);
        return 0;
    case WM_CTLCOLOREDIT:
        SetTextColor(reinterpret_cast<HDC>(wParam), Colors().text); SetBkColor(reinterpret_cast<HDC>(wParam), Colors().card);
        return reinterpret_cast<LRESULT>(g_finderEditBrush);
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintFinder(dc); EndPaint(window, &ps); return 0; }
    case WM_ACTIVATE: if (LOWORD(wParam) == WA_INACTIVE) ShowWindow(window, SW_HIDE); return 0;
    case WM_CLOSE: ShowWindow(window, SW_HIDE); return 0;
    case WM_DESTROY:
        if (g_finderAddress) { HFONT font = reinterpret_cast<HFONT>(SendMessageW(g_finderAddress, WM_GETFONT, 0, 0)); if (font) DeleteObject(font); }
        if (g_finderEditBrush) { DeleteObject(g_finderEditBrush); g_finderEditBrush = nullptr; }
        g_finderAddress = nullptr; g_finderWindow = nullptr; return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void OpenFinder() {
    if (g_finderPath.empty()) {
        g_finderPath = FinderKnownPath(FOLDERID_Downloads);
        if (g_finderPath.empty()) g_finderPath = FinderKnownPath(FOLDERID_Profile);
    }
    if (!g_finderWindow || !IsWindow(g_finderWindow)) {
        HMONITOR monitor = MonitorFromWindow(g_bar, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO info{ sizeof(info) }; GetMonitorInfoW(monitor, &info);
        int x = info.rcMonitor.left + ((info.rcMonitor.right - info.rcMonitor.left) - FINDER_WIDTH) / 2;
        int y = info.rcMonitor.top + ((info.rcMonitor.bottom - info.rcMonitor.top) - FINDER_HEIGHT) / 2;
        g_finderWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_LAYERED, FINDER_CLASS_NAME,
            L"MacosSur Finder", WS_POPUP, x, y, FINDER_WIDTH, FINDER_HEIGHT, nullptr, nullptr,
            GetModuleHandleW(nullptr), nullptr);
        if (g_finderWindow) SetWindowRgn(g_finderWindow, CreateRoundRectRgn(0, 0, FINDER_WIDTH + 1, FINDER_HEIGHT + 1, 18, 18), TRUE);
    }
    if (g_finderWindow) {
        NavigateFinder(g_finderPath, g_finderHistory.empty());
        SetLayeredWindowAttributes(g_finderWindow, 0, Colors().opacity, LWA_ALPHA);
        ShowWindow(g_finderWindow, SW_SHOWNORMAL); SetForegroundWindow(g_finderWindow);
    }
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
    Label(buffer, L"Windows app equivalents · scroll for more", help, 13, Colors().secondary);
    for (int i = 0; i < LAUNCHER_APP_COUNT; ++i) {
        const int row = i / LAUNCHER_COLUMNS;
        if (row < g_launcherScroll || row >= g_launcherScroll + LAUNCHER_VISIBLE_ROWS) continue;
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
        for (int i = 0; i < LAUNCHER_APP_COUNT; ++i) { RECT r = LauncherAppRect(i); if (PtInRect(&r, point)) hover = i; }
        if (hover != g_launcherHover) { g_launcherHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSEWHEEL: {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        const int next = max(0, min(LauncherMaxScroll(), g_launcherScroll + (delta < 0 ? 1 : -1)));
        if (next != g_launcherScroll) { g_launcherScroll = next; g_launcherHover = -1; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        for (int i = 0; i < LAUNCHER_APP_COUNT; ++i) { RECT r = LauncherAppRect(i); if (!PtInRect(&r, point)) continue;
            LaunchApp(i);
            if (i != 9) ShowWindow(window, SW_HIDE);
            break;
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE) ShowWindow(window, SW_HIDE);
        else if (wParam == VK_NEXT || wParam == VK_DOWN) g_launcherScroll = min(LauncherMaxScroll(), g_launcherScroll + 1);
        else if (wParam == VK_PRIOR || wParam == VK_UP) g_launcherScroll = max(0, g_launcherScroll - 1);
        g_launcherHover = -1; InvalidateRect(window, nullptr, FALSE); return 0;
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
        else if (point.x < 160) OpenDockAction(Launchpad);
        else if (g_clipboardHistoryEnabled && point.x >= client.right / 2 - 86 && point.x <= client.right / 2 + 86) ShowClipboardMenu();
        else if (point.x >= client.right - 296 && point.x < client.right - 260) OpenSpotlight();
        else if (point.x >= client.right - 370 && point.x < client.right - 300)
            ShellExecuteW(nullptr, L"open", L"ms-actioncenter:", nullptr, nullptr, SW_SHOWNORMAL);
        else if (point.x >= client.right - 260 && point.x < client.right - 230)
            ShellExecuteW(nullptr, L"open", L"ms-settings:network", nullptr, nullptr, SW_SHOWNORMAL);
        else if (point.x >= client.right - 230 && point.x < client.right - 198)
            ShellExecuteW(nullptr, L"open", L"ms-settings:sound", nullptr, nullptr, SW_SHOWNORMAL);
        else if (point.x >= client.right - 198 && point.x < client.right - 56)
            ShellExecuteW(nullptr, L"open", L"ms-settings:powersleep", nullptr, nullptr, SW_SHOWNORMAL);
        else {
            for (int i = 0; i < g_appMenuCount; ++i) {
                if (!PtInRect(&g_appMenuRects[i], point) || !g_activeApp || !IsWindow(g_activeApp)) continue;
                HMENU menu = GetMenu(g_activeApp);
                HMENU submenu = menu ? GetSubMenu(menu, g_appMenuPositions[i]) : nullptr;
                if (submenu) {
                    POINT drop{ g_appMenuRects[i].left, BAR_HEIGHT }; ClientToScreen(window, &drop);
                    SetForegroundWindow(g_activeApp);
                    TrackPopupMenu(submenu, TPM_RIGHTBUTTON, drop.x, drop.y, 0, g_activeApp, nullptr);
                }
                break;
            }
        }
        return 0;
    }
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintBar(dc); EndPaint(window, &ps); return 0; }
    case WM_DESTROY: KillTimer(window, 1); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK DockProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: SetTimer(window, 1, 120, nullptr); return 0;
    case WM_TIMER: UpdateDockAutoHide(); return 0;
    case WM_MOUSEMOVE: {
        if (!g_dockTrackingMouse) {
            TRACKMOUSEEVENT event{ sizeof(event), TME_LEAVE, window, 0 };
            TrackMouseEvent(&event); g_dockTrackingMouse = true;
        }
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        int hover = -1;
        for (int i = 0; i < 7; ++i) { RECT button = DockButton(i); if (PtInRect(&button, point)) hover = i; }
        if (hover != g_dockHover) { g_dockHover = hover; InvalidateRect(window, nullptr, FALSE); }
        return 0;
    }
    case WM_MOUSELEAVE: g_dockTrackingMouse = false; g_dockHover = -1; InvalidateRect(window, nullptr, FALSE); return 0;
    case WM_LBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        for (int i = 0; i < 7; ++i) { RECT button = DockButton(i); if (PtInRect(&button, point)) { OpenDockAction(i); break; } }
        return 0;
    }
    case WM_RBUTTONUP: {
        POINT point{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        RECT downloads = DockButton(Downloads);
        if (PtInRect(&downloads, point)) ShowDownloadsStack();
        return 0;
    }
    case WM_PAINT: { PAINTSTRUCT ps{}; HDC dc = BeginPaint(window, &ps); PaintDock(dc); EndPaint(window, &ps); return 0; }
    case WM_DESTROY: KillTimer(window, 1); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        SetTimer(window, 2, 180, nullptr);
        SetTimer(window, 3, 2000, nullptr);
        RegisterHotKey(window, HOTKEY_SPOTLIGHT, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE);
        RegisterHotKey(window, HOTKEY_LAUNCHPAD, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'L');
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
    case WM_TIMER:
        if (wParam == 2) HandleHotCorners();
        else if (wParam == 3 && g_windowTitleTheme) RefreshWindowTitleTheme();
        return 0;
    case WM_HOTKEY:
        if (wParam == HOTKEY_SPOTLIGHT) OpenSpotlight();
        else if (wParam == HOTKEY_LAUNCHPAD) OpenDockAction(Launchpad);
        return 0;
    case WM_CLIPBOARDUPDATE:
        CaptureClipboardText();
        if (g_bar) InvalidateRect(g_bar, nullptr, FALSE);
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
        else if (action == LockScreenSettings) { HidePanel(); ShellExecuteW(nullptr, L"open", L"ms-settings:lockscreen", nullptr, nullptr, SW_SHOWNORMAL); }
        else if (action >= Network && action <= Sound) { HidePanel(); OpenSystemAction(action); }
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
        KillTimer(window, 2);
        KillTimer(window, 3);
        UnregisterHotKey(window, HOTKEY_SPOTLIGHT);
        UnregisterHotKey(window, HOTKEY_LAUNCHPAD);
        if (g_foregroundHook) { UnhookWinEvent(g_foregroundHook); g_foregroundHook = nullptr; }
        if (g_windowTitleTheme) { g_windowTitleTheme = false; RefreshWindowTitleTheme(); }
        if (g_clipboardHistoryEnabled) RemoveClipboardFormatListener(window);
        g_clipboardHistory.clear();
        if (g_searchWindow) DestroyWindow(g_searchWindow);
        if (g_previewWindow) DestroyWindow(g_previewWindow);
        if (g_stageWindow) DestroyWindow(g_stageWindow);
        if (g_forceQuitWindow) DestroyWindow(g_forceQuitWindow);
        if (g_activityWindow) DestroyWindow(g_activityWindow);
        if (g_finderWindow) DestroyWindow(g_finderWindow);
        if (g_bar) { DestroyWindow(g_bar); g_bar = nullptr; }
        if (g_dock) { DestroyWindow(g_dock); g_dock = nullptr; }
        Shell_NotifyIconW(NIM_DELETE, &g_tray);
        PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    Gdiplus::GdiplusStartupInput gdiplusInput;
    Gdiplus::GdiplusStartup(&g_gdiplusToken, &gdiplusInput, nullptr);
    LoadPreferences();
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
    WNDCLASSEXW searchClass{ sizeof(searchClass) };
    searchClass.lpfnWndProc = SearchProc; searchClass.hInstance = instance; searchClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); searchClass.lpszClassName = SEARCH_CLASS_NAME;
    if (!RegisterClassExW(&searchClass)) return 8;
    WNDCLASSEXW previewClass{ sizeof(previewClass) };
    previewClass.lpfnWndProc = PreviewProc; previewClass.hInstance = instance; previewClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); previewClass.lpszClassName = PREVIEW_CLASS_NAME;
    if (!RegisterClassExW(&previewClass)) return 9;
    WNDCLASSEXW stageClass{ sizeof(stageClass) };
    stageClass.lpfnWndProc = StageManagerProc; stageClass.hInstance = instance; stageClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); stageClass.lpszClassName = STAGE_CLASS_NAME;
    if (!RegisterClassExW(&stageClass)) return 10;
    WNDCLASSEXW finderClass{ sizeof(finderClass) };
    finderClass.style = CS_DBLCLKS; finderClass.lpfnWndProc = FinderProc; finderClass.hInstance = instance; finderClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); finderClass.lpszClassName = FINDER_CLASS_NAME;
    if (!RegisterClassExW(&finderClass)) return 11;
    WNDCLASSEXW forceQuitClass{ sizeof(forceQuitClass) };
    forceQuitClass.lpfnWndProc = ForceQuitProc; forceQuitClass.hInstance = instance; forceQuitClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); forceQuitClass.lpszClassName = FORCEQUIT_CLASS_NAME;
    if (!RegisterClassExW(&forceQuitClass)) return 12;
    WNDCLASSEXW activityClass{ sizeof(activityClass) };
    activityClass.lpfnWndProc = ActivityMonitorProc; activityClass.hInstance = instance; activityClass.hCursor = LoadCursorW(nullptr, IDC_ARROW); activityClass.lpszClassName = ACTIVITY_CLASS_NAME;
    if (!RegisterClassExW(&activityClass)) return 13;

    HWND initialForeground = GetForegroundWindow();
    DWORD foregroundPid = 0; if (initialForeground) GetWindowThreadProcessId(initialForeground, &foregroundPid);
    if (initialForeground && foregroundPid != GetCurrentProcessId()) g_activeApp = initialForeground;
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
    g_dock = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        DOCK_CLASS_NAME, L"MacosSur Dock", WS_POPUP, 0, 0, DOCK_WIDTH, DOCK_HEIGHT,
        nullptr, nullptr, instance, nullptr);
    if (!g_dock) { DestroyWindow(g_window); return 6; }
    SetLayeredWindowAttributes(g_dock, 0, Colors().opacity, LWA_ALPHA);
    PlaceDock();
    ShowWindow(g_dock, SW_SHOWNOACTIVATE);
    g_foregroundHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr,
        ForegroundChanged, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
    ShowPanel();

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (g_previewImage) { delete g_previewImage; g_previewImage = nullptr; }
    if (g_gdiplusToken) Gdiplus::GdiplusShutdown(g_gdiplusToken);
    return static_cast<int>(message.wParam);
}
