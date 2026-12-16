#include "WindowTracker.h"

#include <dwmapi.h>
#include <algorithm>

WindowTracker* WindowTracker::instance_ = nullptr;

WindowTracker::WindowTracker() {
    instance_ = this;
}

WindowTracker::~WindowTracker() {
    for (const auto hook : hooks_) {
        UnhookWinEvent(hook);
    }
    if (instance_ == this) {
        instance_ = nullptr;
    }
}

bool WindowTracker::Start() {
    const DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
    const DWORD ranges[][2] = {
        {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
        {EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND},
        {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND},
        {EVENT_OBJECT_CREATE, EVENT_OBJECT_HIDE},
        {EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE},
        {EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED}
    };
    for (const auto& range : ranges) {
        const auto hook = SetWinEventHook(range[0], range[1], nullptr, WinEventProc, 0, 0, flags);
        if (hook) {
            hooks_.push_back(hook);
        }
    }
    Refresh(true);
    return !hooks_.empty();
}

void WindowTracker::MarkDirty() {
    dirty_.store(true);
}

const std::vector<WindowInfo>& WindowTracker::Refresh(bool force) {
    const ULONGLONG now = GetTickCount64();
    if (force || (dirty_.exchange(false) && now - lastRefresh_ >= 35) || now - lastRefresh_ >= 1000) {
        Enumerate();
        lastRefresh_ = now;
    }
    return windows_;
}

const std::vector<WindowInfo>& WindowTracker::Windows() const {
    return windows_;
}

BOOL CALLBACK WindowTracker::EnumProc(HWND hwnd, LPARAM lParam) {
    auto* tracker = reinterpret_cast<WindowTracker*>(lParam);
    WindowInfo info;
    if (tracker->ShouldInclude(hwnd, info, static_cast<int>(tracker->windows_.size()))) {
        tracker->windows_.push_back(std::move(info));
    }
    return TRUE;
}

void CALLBACK WindowTracker::WinEventProc(HWINEVENTHOOK, DWORD, HWND hwnd, LONG objectId, LONG childId, DWORD, DWORD) {
    if (instance_ && hwnd && objectId == OBJID_WINDOW && childId == CHILDID_SELF) {
        instance_->MarkDirty();
    }
}

void WindowTracker::Enumerate() {
    windows_.clear();
    EnumWindows(EnumProc, reinterpret_cast<LPARAM>(this));
}

bool WindowTracker::ShouldInclude(HWND hwnd, WindowInfo& info, int zOrder) const {
    if (!IsWindowVisible(hwnd)) {
        return false;
    }

    wchar_t className[128]{};
    GetClassNameW(hwnd, className, static_cast<int>(std::size(className)));
    const std::wstring classView = className;
    const bool taskbar = classView == L"Shell_TrayWnd" || classView == L"Shell_SecondaryTrayWnd";

    DWORD processId = 0;
    GetWindowThreadProcessId(hwnd, &processId);
    if (!taskbar && processId == GetCurrentProcessId()) {
        return false;
    }
    if (!taskbar && (classView == L"Progman" || classView == L"WorkerW" || classView == L"ForegroundStaging")) {
        return false;
    }
    if (!taskbar && IsIconic(hwnd)) {
        return false;
    }

    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return false;
    }

    RECT rect{};
    if (!taskbar) {
        const auto extendedStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        if ((extendedStyle & WS_EX_TOOLWINDOW) != 0 || (extendedStyle & WS_EX_NOACTIVATE) != 0) {
            return false;
        }
        if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect)))) {
            GetWindowRect(hwnd, &rect);
        }
        if (rect.right - rect.left < 100 || rect.bottom - rect.top < 50) {
            return false;
        }
    } else if (!GetWindowRect(hwnd, &rect)) {
        return false;
    }

    info.hwnd = hwnd;
    info.rect = rect;
    info.processId = processId;
    info.kind = taskbar ? TargetKind::Taskbar : TargetKind::Window;
    info.foreground = hwnd == GetForegroundWindow();
    info.zOrder = zOrder;

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
    if (process) {
        wchar_t path[MAX_PATH]{};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameW(process, 0, path, &size)) {
            std::wstring_view full(path, size);
            const auto separator = full.find_last_of(L"\\/");
            info.processName = separator == std::wstring_view::npos ? full : full.substr(separator + 1);
            CharLowerBuffW(info.processName.data(), static_cast<DWORD>(info.processName.size()));
        }
        CloseHandle(process);
    }

    if (!taskbar) {
        const HMONITOR monitor = MonitorFromRect(&rect, MONITOR_DEFAULTTONEAREST);
        MONITORINFO monitorInfo{sizeof(monitorInfo)};
        if (GetMonitorInfoW(monitor, &monitorInfo)) {
            const RECT& bounds = monitorInfo.rcMonitor;
            info.fullscreen = rect.left <= bounds.left + 2 && rect.top <= bounds.top + 2 &&
                rect.right >= bounds.right - 2 && rect.bottom >= bounds.bottom - 2;
        }
    }
    return true;
}
