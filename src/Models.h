#pragma once

#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

enum class TargetKind {
    Window,
    Taskbar,
    Desktop
};

struct WindowInfo {
    HWND hwnd{};
    RECT rect{};
    DWORD processId{};
    std::wstring processName;
    TargetKind kind{TargetKind::Window};
    bool foreground{};
    bool fullscreen{};
    int zOrder{};
};

struct MonitorInfo {
    HMONITOR handle{};
    RECT bounds{};
    RECT workArea{};
    UINT dpi{96};
};

struct VisibleSegment {
    float left{};
    float right{};
    float clipBottom{};
};

struct SurfaceTarget {
    std::intptr_t id{};
    HWND hwnd{};
    RECT rect{};
    TargetKind kind{TargetKind::Window};
    bool foreground{};
    std::vector<VisibleSegment> segments;
};

struct Scene {
    MonitorInfo monitor;
    std::vector<SurfaceTarget> targets;
    bool suppressEffects{};
};

inline float RectWidth(const RECT& rect) {
    return static_cast<float>(rect.right - rect.left);
}

inline float RectHeight(const RECT& rect) {
    return static_cast<float>(rect.bottom - rect.top);
}
