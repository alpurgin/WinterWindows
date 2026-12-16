#include "SettingsWindow.h"
#include "Version.h"

#include <commctrl.h>
#include <algorithm>

namespace {
constexpr wchar_t SettingsClassName[] = L"WinterWindowsSettingsClass";
constexpr int IdIntensity = 1001;
constexpr int IdWind = 1002;
constexpr int IdAccumulation = 1003;
constexpr int IdBrightness = 1004;
constexpr int IdGarlands = 1010;
constexpr int IdBranches = 1011;
constexpr int IdColoredLights = 1012;
constexpr int IdActiveOnly = 1013;
constexpr int IdReduceBattery = 1014;
constexpr int IdAutoStart = 1015;
constexpr int IdBlinkingLights = 1016;
constexpr int IdCursorSweep = 1017;
constexpr int IdFrameRate = 1020;
constexpr int IdReset = 1030;
}

SettingsWindow::~SettingsWindow() {
    if (hwnd_) {
        DestroyWindow(hwnd_);
    }
    if (font_) {
        DeleteObject(font_);
    }
}

void SettingsWindow::Show(HINSTANCE instance, HWND owner, const Settings& settings, Changed changed) {
    instance_ = instance;
    owner_ = owner;
    settings_ = settings;
    changed_ = std::move(changed);
    if (hwnd_ && !IsWindow(hwnd_)) {
        hwnd_ = nullptr;
    }
    if (hwnd_) {
        UpdateControls();
        ShowWindow(hwnd_, SW_SHOWNORMAL);
        SetForegroundWindow(hwnd_);
        return;
    }
    WNDCLASSEXW windowClass{sizeof(windowClass)};
    windowClass.lpfnWndProc = WindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = SettingsClassName;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return;
    }
    hwnd_ = CreateWindowExW(WS_EX_DLGMODALFRAME, SettingsClassName, L"WinterWindows " WINTERWINDOWS_VERSION L" — настройки", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, 430, 680, owner, nullptr, instance, this);
    if (hwnd_) {
        ShowWindow(hwnd_, SW_SHOWNORMAL);
        UpdateWindow(hwnd_);
    }
}

void SettingsWindow::SetSettings(const Settings& settings) {
    settings_ = settings;
    UpdateControls();
}

const Settings& SettingsWindow::CurrentSettings() const {
    return settings_;
}

bool SettingsWindow::IsOpen() const {
    return hwnd_ && IsWindowVisible(hwnd_);
}

HWND SettingsWindow::AddControl(const wchar_t* className, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id) {
    HWND control = CreateWindowExW(0, className, text, WS_CHILD | WS_VISIBLE | style, x, y, width, height, hwnd_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance_, nullptr);
    if (control && font_) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font_), TRUE);
    }
    return control;
}

void SettingsWindow::AddSlider(const wchar_t* label, int x, int y, int id, int minimum, int maximum, int value) {
    AddControl(L"STATIC", label, 0, x, y, 350, 22, 0);
    HWND slider = AddControl(TRACKBAR_CLASSW, L"", TBS_AUTOTICKS | TBS_HORZ, x, y + 22, 360, 38, id);
    SendMessageW(slider, TBM_SETRANGE, TRUE, MAKELPARAM(minimum, maximum));
    SendMessageW(slider, TBM_SETTICFREQ, std::max(1, (maximum - minimum) / 10), 0);
    SendMessageW(slider, TBM_SETPOS, TRUE, value);
}

void SettingsWindow::CreateControls() {
    font_ = CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    AddSlider(L"Интенсивность снега", 24, 20, IdIntensity, 0, 150, 75);
    intensity_ = GetDlgItem(hwnd_, IdIntensity);
    AddSlider(L"Сила ветра", 24, 84, IdWind, 0, 100, 35);
    wind_ = GetDlgItem(hwnd_, IdWind);
    AddSlider(L"Скорость накопления снега", 24, 148, IdAccumulation, 0, 100, 65);
    accumulation_ = GetDlgItem(hwnd_, IdAccumulation);
    AddSlider(L"Яркость украшений", 24, 212, IdBrightness, 25, 100, 85);
    brightness_ = GetDlgItem(hwnd_, IdBrightness);

    garlands_ = AddControl(L"BUTTON", L"Гирлянды на окнах", BS_AUTOCHECKBOX, 24, 278, 360, 24, IdGarlands);
    branches_ = AddControl(L"BUTTON", L"Еловые ветви", BS_AUTOCHECKBOX, 24, 306, 360, 24, IdBranches);
    coloredLights_ = AddControl(L"BUTTON", L"Цветные лампочки", BS_AUTOCHECKBOX, 24, 334, 360, 24, IdColoredLights);
    activeOnly_ = AddControl(L"BUTTON", L"Украшать только активное окно", BS_AUTOCHECKBOX, 24, 362, 360, 24, IdActiveOnly);
    reduceBattery_ = AddControl(L"BUTTON", L"Экономить ресурсы от батареи", BS_AUTOCHECKBOX, 24, 390, 360, 24, IdReduceBattery);
    autoStart_ = AddControl(L"BUTTON", L"Запускать WinterWindows при входе в Windows", BS_AUTOCHECKBOX, 24, 418, 370, 24, IdAutoStart);
    blinkingLights_ = AddControl(L"BUTTON", L"Мигающие гирлянды", BS_AUTOCHECKBOX, 24, 446, 360, 24, IdBlinkingLights);
    cursorSweep_ = AddControl(L"BUTTON", L"Сметать сугробы движением курсора", BS_AUTOCHECKBOX, 24, 474, 360, 24, IdCursorSweep);

    AddControl(L"STATIC", L"Частота кадров", 0, 24, 516, 120, 22, 0);
    frameRate_ = AddControl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, 160, 510, 100, 100, IdFrameRate);
    SendMessageW(frameRate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"30 FPS"));
    SendMessageW(frameRate_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"60 FPS"));
    AddControl(L"BUTTON", L"Сбросить", 0, 24, 568, 110, 34, IdReset);
    AddControl(L"BUTTON", L"Закрыть", 0, 270, 568, 110, 34, IDCANCEL);
    AddControl(L"STATIC", L"Версия " WINTERWINDOWS_VERSION L" · Windows 11 x64", 0, 24, 610, 360, 20, 0);
    UpdateControls();
}

void SettingsWindow::UpdateControls() {
    if (!hwnd_) {
        return;
    }
    updating_ = true;
    SendMessageW(intensity_, TBM_SETPOS, TRUE, static_cast<LPARAM>(settings_.snowIntensity * 100));
    SendMessageW(wind_, TBM_SETPOS, TRUE, static_cast<LPARAM>(settings_.wind * 100));
    SendMessageW(accumulation_, TBM_SETPOS, TRUE, static_cast<LPARAM>(settings_.accumulation * 100));
    SendMessageW(brightness_, TBM_SETPOS, TRUE, static_cast<LPARAM>(settings_.brightness * 100));
    SendMessageW(garlands_, BM_SETCHECK, settings_.garlands ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(branches_, BM_SETCHECK, settings_.branches ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(coloredLights_, BM_SETCHECK, settings_.colorLights ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(blinkingLights_, BM_SETCHECK, settings_.blinkingLights ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(cursorSweep_, BM_SETCHECK, settings_.cursorSweep ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(activeOnly_, BM_SETCHECK, settings_.activeWindowOnly ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(reduceBattery_, BM_SETCHECK, settings_.reduceOnBattery ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(autoStart_, BM_SETCHECK, settings_.autoStart ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(frameRate_, CB_SETCURSEL, settings_.frameRate == 60 ? 1 : 0, 0);
    updating_ = false;
}

void SettingsWindow::ReadControls() {
    settings_.snowIntensity = static_cast<float>(SendMessageW(intensity_, TBM_GETPOS, 0, 0)) / 100.0f;
    settings_.wind = static_cast<float>(SendMessageW(wind_, TBM_GETPOS, 0, 0)) / 100.0f;
    settings_.accumulation = static_cast<float>(SendMessageW(accumulation_, TBM_GETPOS, 0, 0)) / 100.0f;
    settings_.brightness = static_cast<float>(SendMessageW(brightness_, TBM_GETPOS, 0, 0)) / 100.0f;
    settings_.garlands = SendMessageW(garlands_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.branches = SendMessageW(branches_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.colorLights = SendMessageW(coloredLights_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.blinkingLights = SendMessageW(blinkingLights_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.cursorSweep = SendMessageW(cursorSweep_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.activeWindowOnly = SendMessageW(activeOnly_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.reduceOnBattery = SendMessageW(reduceBattery_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.autoStart = SendMessageW(autoStart_, BM_GETCHECK, 0, 0) == BST_CHECKED;
    settings_.frameRate = SendMessageW(frameRate_, CB_GETCURSEL, 0, 0) == 1 ? 60 : 30;
    settings_.Clamp();
}

void SettingsWindow::Notify(bool autoStartChanged) {
    if (!updating_ && changed_) {
        changed_(settings_, autoStartChanged);
    }
}

LRESULT SettingsWindow::HandleMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            CreateControls();
            return 0;
        case WM_HSCROLL:
            ReadControls();
            Notify();
            return 0;
        case WM_COMMAND: {
            const int id = LOWORD(wParam);
            const int notification = HIWORD(wParam);
            if (id == IDCANCEL) {
                DestroyWindow(hwnd_);
                return 0;
            }
            if (id == IdReset && notification == BN_CLICKED) {
                const bool autoStart = settings_.autoStart;
                settings_ = Settings{};
                settings_.autoStart = autoStart;
                UpdateControls();
                Notify();
                return 0;
            }
            if ((notification == BN_CLICKED || notification == CBN_SELCHANGE) && id >= IdGarlands) {
                const bool startChanged = id == IdAutoStart;
                ReadControls();
                Notify(startChanged);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(hwnd_);
            return 0;
        case WM_NCDESTROY: {
            const HWND destroyed = hwnd_;
            SetWindowLongPtrW(destroyed, GWLP_USERDATA, 0);
            hwnd_ = nullptr;
            return DefWindowProcW(destroyed, message, wParam, lParam);
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd_, message, wParam, lParam);
}

LRESULT CALLBACK SettingsWindow::WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    SettingsWindow* window = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        window = static_cast<SettingsWindow*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
        window->hwnd_ = hwnd;
    }
    if (window) {
        return window->HandleMessage(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
