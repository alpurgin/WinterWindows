#include "App.h"

#include "SceneBuilder.h"
#include "Version.h"
#include <shellapi.h>
#include <shellscalingapi.h>
#include <chrono>

namespace {
constexpr wchar_t AppClassName[] = L"WinterWindowsMessageClass";
constexpr UINT TrayMessage = WM_APP + 1;
constexpr UINT_PTR FrameTimer = 1;
constexpr int CommandSettings = 2001;
constexpr int CommandPause = 2002;
constexpr int CommandAutoStart = 2003;
constexpr int CommandExit = 2020;
}

App::~App() {
    if (hwnd_) {
        KillTimer(hwnd_, FrameTimer);
        UnregisterHotKey(hwnd_, 1);
        UnregisterHotKey(hwnd_, 2);
        UnregisterHotKey(hwnd_, 3);
    }
    if (trayData_.hWnd) {
        Shell_NotifyIconW(NIM_DELETE, &trayData_);
    }
    if (trayIcon_) {
        DestroyIcon(trayIcon_);
    }
    overlays_.clear();
    if (mutex_) {
        ReleaseMutex(mutex_);
        CloseHandle(mutex_);
    }
    if (comInitialized_) {
        CoUninitialize();
    }
}

int App::Run(HINSTANCE instance) {
    instance_ = instance;
    mutex_ = CreateMutexW(nullptr, TRUE, L"Local\\WinterWindows.SingleInstance");
    if (!mutex_ || GetLastError() == ERROR_ALREADY_EXISTS) {
        return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
        return 1;
    }
    comInitialized_ = true;
    settings_ = store_.Load();
    if (!Initialize()) {
        return 1;
    }
    tracker_.Start();
    RebuildOverlays();
    AddTrayIcon();
    RegisterHotKey(hwnd_, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'N');
    RegisterHotKey(hwnd_, 2, MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT, 'N');
    RegisterHotKey(hwnd_, 3, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'S');
    SetTimer(hwnd_, FrameTimer, 15, nullptr);
    running_ = true;

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    running_ = false;
    store_.Save(settings_);
    return static_cast<int>(message.wParam);
}

bool App::Initialize() {
    WNDCLASSEXW windowClass{sizeof(windowClass)};
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance_;
    windowClass.lpszClassName = AppClassName;
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }
    hwnd_ = CreateWindowExW(0, AppClassName, L"WinterWindows", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, instance_, this);
    return hwnd_ != nullptr;
}

void App::RebuildOverlays() {
    overlays_.clear();
    std::vector<MonitorInfo> monitors;
    EnumDisplayMonitors(nullptr, nullptr, MonitorProc, reinterpret_cast<LPARAM>(&monitors));
    for (const auto& monitor : monitors) {
        auto overlay = std::make_unique<Overlay>();
        if (overlay->Create(instance_, monitor)) {
            overlays_.push_back(std::move(overlay));
        }
    }
    lastFrame_ = {};
}

BOOL CALLBACK App::MonitorProc(HMONITOR monitor, HDC, RECT*, LPARAM data) {
    auto* monitors = reinterpret_cast<std::vector<MonitorInfo>*>(data);
    MONITORINFO info{sizeof(info)};
    if (!GetMonitorInfoW(monitor, &info)) {
        return TRUE;
    }
    UINT dpiX = 96;
    UINT dpiY = 96;
    GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
    monitors->push_back({monitor, info.rcMonitor, info.rcWork, dpiX});
    return TRUE;
}

void App::Tick() {
    const auto now = std::chrono::steady_clock::now();
    const bool reduced = settings_.reduceOnBattery && OnBattery();
    const int frameRate = reduced ? std::min(settings_.frameRate, 30) : settings_.frameRate;
    if (lastFrame_.time_since_epoch().count() != 0) {
        const float elapsedMs = std::chrono::duration<float, std::milli>(now - lastFrame_).count();
        if (elapsedMs < 1000.0f / static_cast<float>(frameRate) - 1.0f) {
            return;
        }
    }
    const float delta = lastFrame_.time_since_epoch().count() == 0 ? 1.0f / frameRate : std::chrono::duration<float>(now - lastFrame_).count();
    const double seconds = std::chrono::duration<double>(now.time_since_epoch()).count();
    lastFrame_ = now;
    const auto& windows = tracker_.Refresh();

    for (const auto& overlay : overlays_) {
        MONITORINFO info{sizeof(info)};
        if (!GetMonitorInfoW(overlay->Monitor(), &info)) {
            continue;
        }
        UINT dpiX = 96;
        UINT dpiY = 96;
        GetDpiForMonitor(overlay->Monitor(), MDT_EFFECTIVE_DPI, &dpiX, &dpiY);
        const MonitorInfo monitor{overlay->Monitor(), info.rcMonitor, info.rcWork, dpiX};
        const Scene scene = BuildScene(monitor, windows, settings_.activeWindowOnly);
        if (settings_.paused || scene.suppressEffects) {
            overlay->Clear();
        } else {
            overlay->Render(scene, settings_, delta, seconds, reduced);
        }
    }
}

void App::ShowTrayMenu() {
    HMENU menu = CreatePopupMenu();
    HMENU presets = CreatePopupMenu();
    if (!menu || !presets) {
        if (presets) DestroyMenu(presets);
        if (menu) DestroyMenu(menu);
        return;
    }
    AppendMenuW(presets, MF_STRING, 2010, L"Тихий снег");
    AppendMenuW(presets, MF_STRING, 2011, L"Рождественская елка");
    AppendMenuW(presets, MF_STRING, 2012, L"Новогодняя ночь");
    AppendMenuW(presets, MF_STRING, 2013, L"Минимум ресурсов");
    AppendMenuW(menu, MF_STRING, CommandSettings, L"Настройки…");
    AppendMenuW(menu, MF_STRING | (settings_.paused ? MF_CHECKED : 0), CommandPause, settings_.paused ? L"Продолжить" : L"Пауза");
    AppendMenuW(menu, MF_POPUP, reinterpret_cast<UINT_PTR>(presets), L"Готовые стили");
    AppendMenuW(menu, MF_STRING | (settings_.autoStart ? MF_CHECKED : 0), CommandAutoStart, L"Запускать с Windows");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CommandExit, L"Выйти");

    POINT point{};
    GetCursorPos(&point);
    SetForegroundWindow(hwnd_);
    const int command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, point.x, point.y, 0, hwnd_, nullptr);
    if (command != 0) {
        ExecuteCommand(command);
    }
    DestroyMenu(menu);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
}

void App::ShowSettings() {
    settingsWindow_.Show(instance_, hwnd_, settings_, [this](const Settings& settings, bool autoStartChanged) {
        settings_ = settings;
        if (autoStartChanged) {
            SetAutoStart(settings_.autoStart);
        }
        store_.Save(settings_);
        UpdateTrayIcon();
    });
}

void App::ExecuteCommand(int command) {
    switch (command) {
        case CommandSettings:
            ShowSettings();
            break;
        case CommandPause:
            settings_.paused = !settings_.paused;
            UpdateTrayIcon();
            break;
        case CommandAutoStart:
            settings_.autoStart = !settings_.autoStart;
            SetAutoStart(settings_.autoStart);
            store_.Save(settings_);
            if (settingsWindow_.IsOpen()) {
                settingsWindow_.SetSettings(settings_);
            }
            break;
        case CommandExit:
            DestroyWindow(hwnd_);
            break;
        default:
            if (command >= 2010 && command <= 2013) {
                ApplyPreset(command - 2010);
            }
            break;
    }
}

void App::ApplyPreset(int preset) {
    settings_.paused = false;
    switch (preset) {
        case 0:
            settings_.snowIntensity = 0.4f;
            settings_.wind = 0.18f;
            settings_.accumulation = 0.45f;
            settings_.brightness = 0.65f;
            settings_.colorLights = false;
            settings_.blinkingLights = false;
            settings_.activeWindowOnly = true;
            break;
        case 1:
            settings_.snowIntensity = 0.8f;
            settings_.wind = 0.3f;
            settings_.accumulation = 0.7f;
            settings_.brightness = 0.9f;
            settings_.garlands = true;
            settings_.branches = true;
            settings_.colorLights = true;
            settings_.blinkingLights = true;
            settings_.activeWindowOnly = false;
            break;
        case 2:
            settings_.snowIntensity = 1.15f;
            settings_.wind = 0.55f;
            settings_.accumulation = 0.85f;
            settings_.brightness = 1.0f;
            settings_.garlands = true;
            settings_.branches = true;
            settings_.colorLights = true;
            settings_.blinkingLights = true;
            settings_.activeWindowOnly = false;
            break;
        case 3:
            settings_.snowIntensity = 0.28f;
            settings_.wind = 0.12f;
            settings_.accumulation = 0.25f;
            settings_.brightness = 0.55f;
            settings_.frameRate = 30;
            settings_.blinkingLights = false;
            settings_.activeWindowOnly = true;
            settings_.reduceOnBattery = true;
            break;
        default:
            break;
    }
    store_.Save(settings_);
    if (settingsWindow_.IsOpen()) {
        settingsWindow_.SetSettings(settings_);
    }
    UpdateTrayIcon();
}

void App::AddTrayIcon() {
    trayIcon_ = CreateWinterIcon();
    trayData_.cbSize = sizeof(trayData_);
    trayData_.hWnd = hwnd_;
    trayData_.uID = 1;
    trayData_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    trayData_.uCallbackMessage = TrayMessage;
    trayData_.hIcon = trayIcon_ ? trayIcon_ : LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(trayData_.szTip, L"WinterWindows " WINTERWINDOWS_VERSION L" — снег и праздничные окна");
    Shell_NotifyIconW(NIM_ADD, &trayData_);
}

void App::UpdateTrayIcon() {
    if (!trayData_.hWnd) {
        return;
    }
    wcscpy_s(trayData_.szTip, settings_.paused ? L"WinterWindows " WINTERWINDOWS_VERSION L" — пауза" : L"WinterWindows " WINTERWINDOWS_VERSION L" — снег и праздничные окна");
    Shell_NotifyIconW(NIM_MODIFY, &trayData_);
}

HICON App::CreateWinterIcon() {
    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP color = CreateCompatibleBitmap(screen, 32, 32);
    HBITMAP mask = CreateBitmap(32, 32, 1, 1, nullptr);
    HBITMAP oldColor = static_cast<HBITMAP>(SelectObject(dc, color));
    HBRUSH background = CreateSolidBrush(RGB(15, 35, 58));
    HBRUSH tree = CreateSolidBrush(RGB(24, 125, 77));
    HBRUSH trunk = CreateSolidBrush(RGB(105, 65, 35));
    const RECT iconBounds{0, 0, 32, 32};
    FillRect(dc, &iconBounds, background);
    const POINT top[] = {{16, 2}, {6, 15}, {26, 15}};
    const POINT middle[] = {{16, 7}, {3, 23}, {29, 23}};
    const POINT bottom[] = {{16, 13}, {1, 29}, {31, 29}};
    SelectObject(dc, tree);
    Polygon(dc, top, 3);
    Polygon(dc, middle, 3);
    Polygon(dc, bottom, 3);
    SelectObject(dc, trunk);
    Rectangle(dc, 13, 26, 19, 32);
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Ellipse(dc, 5, 5, 8, 8);
    Ellipse(dc, 25, 8, 28, 11);
    Ellipse(dc, 4, 24, 7, 27);
    SelectObject(dc, oldColor);
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmColor = color;
    info.hbmMask = mask;
    HICON icon = CreateIconIndirect(&info);
    DeleteObject(color);
    DeleteObject(mask);
    DeleteObject(background);
    DeleteObject(tree);
    DeleteObject(trunk);
    DeleteDC(dc);
    ReleaseDC(nullptr, screen);
    return icon;
}

bool App::OnBattery() const {
    SYSTEM_POWER_STATUS status{};
    return GetSystemPowerStatus(&status) && status.ACLineStatus == 0;
}

LRESULT App::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_TIMER:
            if (wParam == FrameTimer) {
                Tick();
            }
            return 0;
        case TrayMessage:
            if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_CONTEXTMENU) {
                ShowTrayMenu();
            } else if (LOWORD(lParam) == WM_LBUTTONUP || LOWORD(lParam) == WM_LBUTTONDBLCLK) {
                ShowSettings();
            }
            return 0;
        case WM_COMMAND:
            ExecuteCommand(LOWORD(wParam));
            return 0;
        case WM_HOTKEY:
            if (wParam == 1) {
                ExecuteCommand(CommandPause);
            } else if (wParam == 2) {
                static int preset = 0;
                ApplyPreset(preset++ % 4);
            } else if (wParam == 3) {
                ShowSettings();
            }
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_SETTINGCHANGE:
            RebuildOverlays();
            tracker_.MarkDirty();
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd_, message, wParam, lParam);
    }
}

LRESULT CALLBACK App::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    App* app = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        app = static_cast<App*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(app));
        app->hwnd_ = hwnd;
    }
    if (app) {
        return app->HandleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
