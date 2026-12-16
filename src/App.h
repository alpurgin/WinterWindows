#pragma once

#include "Overlay.h"
#include "Settings.h"
#include "SettingsWindow.h"
#include "WindowTracker.h"
#include <shellapi.h>
#include <chrono>
#include <memory>
#include <vector>

class App {
public:
    ~App();
    int Run(HINSTANCE instance);

private:
    static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
    static BOOL CALLBACK MonitorProc(HMONITOR monitor, HDC dc, RECT* rect, LPARAM data);
    LRESULT HandleMessage(UINT message, WPARAM wParam, LPARAM lParam);
    bool Initialize();
    void RebuildOverlays();
    void Tick();
    void ShowTrayMenu();
    void ShowSettings();
    void ExecuteCommand(int command);
    void ApplyPreset(int preset);
    void AddTrayIcon();
    void UpdateTrayIcon();
    HICON CreateWinterIcon();
    bool OnBattery() const;

    HINSTANCE instance_{};
    HWND hwnd_{};
    HANDLE mutex_{};
    HICON trayIcon_{};
    NOTIFYICONDATAW trayData_{};
    WindowTracker tracker_;
    SettingsStore store_;
    Settings settings_;
    SettingsWindow settingsWindow_;
    std::vector<std::unique_ptr<Overlay>> overlays_;
    std::chrono::steady_clock::time_point lastFrame_{};
    bool running_{};
    bool comInitialized_{};
};
