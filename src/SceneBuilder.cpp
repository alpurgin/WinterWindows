#include "SceneBuilder.h"

#include <algorithm>
#include <cmath>

namespace {
void SubtractInterval(std::vector<VisibleSegment>& segments, float left, float right) {
    std::vector<VisibleSegment> result;
    result.reserve(segments.size() + 1);
    for (const auto& segment : segments) {
        if (right <= segment.left || left >= segment.right) {
            result.push_back(segment);
            continue;
        }
        if (left > segment.left) {
            result.push_back({segment.left, std::min(left, segment.right), segment.clipBottom});
        }
        if (right < segment.right) {
            result.push_back({std::max(right, segment.left), segment.right, segment.clipBottom});
        }
    }
    segments = std::move(result);
}
}

Scene BuildScene(const MonitorInfo& monitor, const std::vector<WindowInfo>& windows, bool) {
    Scene scene;
    scene.monitor = monitor;
    for (const auto& window : windows) {
        if (window.kind == TargetKind::Window && window.foreground && window.fullscreen) {
            scene.suppressEffects = true;
            return scene;
        }
    }

    bool hasTaskbar = false;
    const float scale = static_cast<float>(monitor.dpi) / 96.0f;
    for (const auto& target : windows) {
        const float width = RectWidth(target.rect);
        const float height = RectHeight(target.rect);
        if (target.kind == TargetKind::Taskbar && (height < 4 || width < 40)) {
            continue;
        }
        if (target.kind == TargetKind::Window && (width < 100 || height < 50)) {
            continue;
        }
        const float y = static_cast<float>(target.rect.top);
        if (y < monitor.bounds.top - 2 || y > monitor.bounds.bottom + 2) {
            continue;
        }
        const float inset = target.kind == TargetKind::Window ? 7.0f * scale : 0.0f;
        const float left = std::max(static_cast<float>(target.rect.left) + inset, static_cast<float>(monitor.bounds.left));
        const float right = std::min(static_cast<float>(target.rect.right) - inset, static_cast<float>(monitor.bounds.right));
        if (right - left < 12) {
            continue;
        }

        SurfaceTarget surface;
        surface.id = reinterpret_cast<std::intptr_t>(target.hwnd);
        surface.hwnd = target.hwnd;
        surface.rect = target.rect;
        surface.kind = target.kind;
        surface.foreground = target.foreground;
        surface.segments.push_back({left, right, y + 72.0f * scale});

        for (const auto& occluder : windows) {
            if (occluder.hwnd == target.hwnd || occluder.zOrder >= target.zOrder) {
                continue;
            }
            if (occluder.kind == TargetKind::Taskbar && RectHeight(occluder.rect) < 4) {
                continue;
            }
            const float occluderLeft = static_cast<float>(occluder.rect.left);
            const float occluderRight = static_cast<float>(occluder.rect.right);
            const float occluderTop = static_cast<float>(occluder.rect.top);
            const float occluderBottom = static_cast<float>(occluder.rect.bottom);
            if (occluderTop <= y + 1 && occluderBottom >= y - 1) {
                SubtractInterval(surface.segments, occluderLeft, occluderRight);
            } else if (occluderTop > y) {
                for (auto& segment : surface.segments) {
                    if (occluderRight > segment.left && occluderLeft < segment.right) {
                        segment.clipBottom = std::min(segment.clipBottom, occluderTop);
                    }
                }
            }
            if (surface.segments.empty()) {
                break;
            }
        }
        surface.segments.erase(std::remove_if(surface.segments.begin(), surface.segments.end(), [y](const VisibleSegment& segment) {
            return segment.right - segment.left < 2 || segment.clipBottom <= y;
        }), surface.segments.end());
        if (!surface.segments.empty()) {
            hasTaskbar = hasTaskbar || target.kind == TargetKind::Taskbar;
            scene.targets.push_back(std::move(surface));
        }
    }

    if (!hasTaskbar) {
        SurfaceTarget desktop;
        desktop.id = -static_cast<std::intptr_t>(reinterpret_cast<std::uintptr_t>(monitor.handle) + 1);
        desktop.kind = TargetKind::Desktop;
        desktop.rect = monitor.bounds;
        desktop.rect.top = monitor.bounds.bottom - 1;
        desktop.segments.push_back({static_cast<float>(monitor.bounds.left), static_cast<float>(monitor.bounds.right), static_cast<float>(monitor.bounds.bottom)});
        scene.targets.push_back(std::move(desktop));
    }
    return scene;
}
