#pragma once

#include "Models.h"
#include <atomic>
#include <vector>

class WindowTracker {
public:
    WindowTracker();
    ~WindowTracker();

    bool Start();
    void MarkDirty();
    const std::vector<WindowInfo>& Refresh(bool force = false);
    const std::vector<WindowInfo>& Windows() const;

private:
    static BOOL CALLBACK EnumProc(HWND hwnd, LPARAM lParam);
    static void CALLBACK WinEventProc(HWINEVENTHOOK hook, DWORD event, HWND hwnd, LONG objectId, LONG childId, DWORD threadId, DWORD time);
    void Enumerate();
    bool ShouldInclude(HWND hwnd, WindowInfo& info, int zOrder) const;

    std::vector<WindowInfo> windows_;
    std::vector<HWINEVENTHOOK> hooks_;
    std::atomic<bool> dirty_{true};
    ULONGLONG lastRefresh_{};
    static WindowTracker* instance_;
};
