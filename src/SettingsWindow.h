#pragma once

#include "Settings.h"
#include <windows.h>
#include <functional>

class SettingsWindow {
public:
    using Changed = std::function<void(const Settings&, bool)>;

    ~SettingsWindow();
    void Show(HINSTANCE instance, HWND owner, const Settings& settings, Changed changed);
    void SetSettings(const Settings& settings);
    const Settings& CurrentSettings() const;
    bool IsOpen() const;

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void CreateControls();
    void UpdateControls();
    void ReadControls();
    HWND AddControl(const wchar_t* className, const wchar_t* text, DWORD style, int x, int y, int width, int height, int id);
    void AddSlider(const wchar_t* label, int x, int y, int id, int minimum, int maximum, int value);
    void Notify(bool autoStartChanged = false);

    HINSTANCE instance_{};
    HWND hwnd_{};
    HWND owner_{};
    HFONT font_{};
    HWND intensity_{};
    HWND wind_{};
    HWND accumulation_{};
    HWND brightness_{};
    HWND garlands_{};
    HWND branches_{};
    HWND coloredLights_{};
    HWND blinkingLights_{};
    HWND cursorSweep_{};
    HWND activeOnly_{};
    HWND reduceBattery_{};
    HWND autoStart_{};
    HWND frameRate_{};
    Settings settings_{};
    Changed changed_;
    bool updating_{};
};
