#include "DecorationEngine.h"

#include <d2d1helper.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace {
D2D1_COLOR_F LightColor(int index, bool colored, float alpha) {
    if (!colored) {
        return D2D1::ColorF(1.0f, 0.79f, 0.39f, alpha);
    }
    switch (index % 4) {
        case 0: return D2D1::ColorF(1.0f, 0.22f, 0.15f, alpha);
        case 1: return D2D1::ColorF(0.2f, 0.85f, 1.0f, alpha);
        case 2: return D2D1::ColorF(1.0f, 0.72f, 0.15f, alpha);
        default: return D2D1::ColorF(0.35f, 1.0f, 0.5f, alpha);
    }
}
}

void DecorationEngine::Draw(ID2D1DeviceContext* context, const Scene& scene, const Settings& settings, double nowSeconds) {
    if (!settings.garlands && !settings.branches) {
        return;
    }
    const float scale = static_cast<float>(scene.monitor.dpi) / 96.0f;
    context->SetTransform(D2D1::Matrix3x2F::Translation(-static_cast<float>(scene.monitor.bounds.left), -static_cast<float>(scene.monitor.bounds.top)));
    for (const auto& target : scene.targets) {
        if (target.kind != TargetKind::Window || (settings.activeWindowOnly && !target.foreground)) {
            continue;
        }
        const float width = RectWidth(target.rect);
        const float height = RectHeight(target.rect);
        if (width < 180.0f * scale || height < 80.0f * scale) {
            continue;
        }
        if (target.rect.left <= scene.monitor.bounds.left + 2 && target.rect.top <= scene.monitor.bounds.top + 2 &&
            target.rect.right >= scene.monitor.bounds.right - 2 && target.rect.bottom >= scene.monitor.bounds.bottom - 2) {
            continue;
        }
        for (const auto& segment : target.segments) {
            const auto clip = D2D1::RectF(segment.left, static_cast<float>(target.rect.top) - 30.0f * scale, segment.right, segment.clipBottom);
            context->PushAxisAlignedClip(clip, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
            DrawGarland(context, target, settings, nowSeconds, scale);
            context->PopAxisAlignedClip();
        }
    }
    context->SetTransform(D2D1::Matrix3x2F::Identity());
}

void DecorationEngine::DrawGarland(ID2D1DeviceContext* context, const SurfaceTarget& target, const Settings& settings, double nowSeconds, float scale) {
    const float left = static_cast<float>(target.rect.left) + 10.0f * scale;
    const float right = static_cast<float>(target.rect.right) - 10.0f * scale;
    const float top = static_cast<float>(target.rect.top) + 5.0f * scale;
    const float width = right - left;
    if (width <= 10.0f) {
        return;
    }

    if (settings.branches) {
        const float branchLength = std::min(54.0f * scale, width * 0.16f);
        DrawBranch(context, D2D1::Point2F(left, top), branchLength, 12.0f, false, scale, settings.brightness);
        DrawBranch(context, D2D1::Point2F(right, top), branchLength, 12.0f, true, scale, settings.brightness);
    }
    if (!settings.garlands) {
        return;
    }

    const float sag = std::min(27.0f * scale, width * 0.065f) + 6.0f * scale;
    std::vector<D2D1_POINT_2F> points;
    std::vector<float> lengths(1, 0.0f);
    constexpr int pointCount = 48;
    points.reserve(pointCount + 1);
    for (int index = 0; index <= pointCount; ++index) {
        const float t = static_cast<float>(index) / pointCount;
        points.push_back(D2D1::Point2F(left + width * t, top + sag * 4.0f * t * (1.0f - t)));
        if (index > 0) {
            const float dx = points[index].x - points[index - 1].x;
            const float dy = points[index].y - points[index - 1].y;
            lengths.push_back(lengths.back() + std::sqrt(dx * dx + dy * dy));
        }
    }

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> wire;
    context->CreateSolidColorBrush(D2D1::ColorF(0.035f, 0.12f, 0.07f, 0.92f * settings.brightness), &wire);
    Microsoft::WRL::ComPtr<ID2D1Factory> factory;
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    context->GetFactory(&factory);
    if (SUCCEEDED(factory->CreatePathGeometry(&geometry)) && SUCCEEDED(geometry->Open(&sink))) {
        sink->BeginFigure(points.front(), D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLines(points.data() + 1, static_cast<UINT32>(points.size() - 1));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        context->DrawGeometry(geometry.Get(), wire.Get(), 1.5f * scale);
    }

    const float spacing = 34.0f * scale;
    int bulbIndex = 0;
    for (float distance = spacing * 0.55f; distance < lengths.back(); distance += spacing, ++bulbIndex) {
        const auto upper = std::upper_bound(lengths.begin(), lengths.end(), distance);
        const std::size_t segment = std::min<std::size_t>(static_cast<std::size_t>(upper - lengths.begin()), points.size() - 1);
        const std::size_t previous = segment - 1;
        const float segmentLength = std::max(0.001f, lengths[segment] - lengths[previous]);
        const float t = (distance - lengths[previous]) / segmentLength;
        const float x = points[previous].x + (points[segment].x - points[previous].x) * t;
        const float y = points[previous].y + (points[segment].y - points[previous].y) * t;
        const float phase = static_cast<float>(nowSeconds) * (settings.blinkingLights ? 3.2f : 1.2f) + static_cast<float>(bulbIndex) * 1.73f;
        const float wave = 0.5f + 0.5f * std::sin(phase);
        const float shimmer = settings.blinkingLights ? 0.16f + 0.84f * wave * wave : 0.88f + 0.12f * wave;
        const float alpha = settings.brightness * shimmer;
        const auto color = LightColor(bulbIndex + static_cast<int>(reinterpret_cast<std::uintptr_t>(target.hwnd) & 3), settings.colorLights, alpha);
        context->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(x, y + 3.5f * scale), wire.Get(), 1.3f * scale);

        Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> glow;
        context->CreateSolidColorBrush(D2D1::ColorF(color.r, color.g, color.b, alpha * 0.09f), &glow);
        context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y + 5.0f * scale), 11.0f * scale, 11.0f * scale), glow.Get());
        glow->SetColor(D2D1::ColorF(color.r, color.g, color.b, alpha * 0.2f));
        context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y + 5.0f * scale), 6.5f * scale, 6.5f * scale), glow.Get());
        glow->SetColor(color);
        context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y + 5.0f * scale), 2.5f * scale, 3.2f * scale), glow.Get());
        glow->SetColor(D2D1::ColorF(1.0f, 1.0f, 0.9f, alpha * 0.8f));
        context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x - 0.6f * scale, y + 4.0f * scale), 0.7f * scale, 0.8f * scale), glow.Get());
    }
}

void DecorationEngine::DrawBranch(ID2D1DeviceContext* context, D2D1_POINT_2F origin, float length, float angle, bool mirror, float scale, float opacity) {
    const auto transform = D2D1::Matrix3x2F::Scale(mirror ? -1.0f : 1.0f, 1.0f) *
        D2D1::Matrix3x2F::Rotation(angle) * D2D1::Matrix3x2F::Translation(origin.x, origin.y);
    D2D1_MATRIX_3X2_F previousTransform;
    context->GetTransform(&previousTransform);
    context->SetTransform(transform * previousTransform);

    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> stem;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> darkNeedles;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> greenNeedles;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> lightNeedles;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> frost;
    context->CreateSolidColorBrush(D2D1::ColorF(0.18f, 0.1f, 0.04f, 0.85f * opacity), &stem);
    context->CreateSolidColorBrush(D2D1::ColorF(0.012f, 0.12f, 0.065f, 0.98f * opacity), &darkNeedles);
    context->CreateSolidColorBrush(D2D1::ColorF(0.025f, 0.29f, 0.14f, 0.96f * opacity), &greenNeedles);
    context->CreateSolidColorBrush(D2D1::ColorF(0.1f, 0.43f, 0.22f, 0.88f * opacity), &lightNeedles);
    context->CreateSolidColorBrush(D2D1::ColorF(0.78f, 0.91f, 0.91f, 0.42f * opacity), &frost);

    const D2D1_POINT_2F p0 = D2D1::Point2F(0, 0);
    const D2D1_POINT_2F p1 = D2D1::Point2F(length * 0.48f, -length * 0.22f);
    const D2D1_POINT_2F p2 = D2D1::Point2F(length, length * 0.08f);
    Microsoft::WRL::ComPtr<ID2D1Factory> factory;
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> stemGeometry;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    context->GetFactory(&factory);
    if (SUCCEEDED(factory->CreatePathGeometry(&stemGeometry)) && SUCCEEDED(stemGeometry->Open(&sink))) {
        sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(p1, p2));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        context->DrawGeometry(stemGeometry.Get(), darkNeedles.Get(), 1.8f * scale);
        context->DrawGeometry(stemGeometry.Get(), stem.Get(), 0.8f * scale);
    }

    auto pointOnStem = [p0, p1, p2](float t) {
        const float u = 1.0f - t;
        return D2D1::Point2F(u * u * p0.x + 2.0f * u * t * p1.x + t * t * p2.x,
            u * u * p0.y + 2.0f * u * t * p1.y + t * t * p2.y);
    };
    auto tangentOnStem = [p0, p1, p2](float t) {
        D2D1_POINT_2F tangent = D2D1::Point2F(2.0f * (1.0f - t) * (p1.x - p0.x) + 2.0f * t * (p2.x - p1.x),
            2.0f * (1.0f - t) * (p1.y - p0.y) + 2.0f * t * (p2.y - p1.y));
        const float magnitude = std::max(0.001f, std::sqrt(tangent.x * tangent.x + tangent.y * tangent.y));
        tangent.x /= magnitude;
        tangent.y /= magnitude;
        return tangent;
    };

    constexpr int bundles = 14;
    for (int index = 0; index < bundles; ++index) {
        const float t = (static_cast<float>(index) + 0.45f) / bundles;
        const auto base = pointOnStem(t);
        const auto tangent = tangentOnStem(t);
        const D2D1_POINT_2F normal = D2D1::Point2F(-tangent.y, tangent.x);
        const float fullness = std::sin(std::numbers::pi_v<float> * (0.12f + t * 0.8f));
        const float needleLength = (8.0f + 9.0f * fullness) * (1.0f - t * 0.52f) * scale;
        for (int side = -1; side <= 1; side += 2) {
            for (int needle = 0; needle < 2; ++needle) {
                const float variation = 1.0f - needle * 0.15f;
                const float forward = 0.28f + needle * 0.2f;
                const auto middle = D2D1::Point2F(
                    base.x + normal.x * side * needleLength * 0.48f + tangent.x * needleLength * forward * 0.35f,
                    base.y + normal.y * side * needleLength * 0.48f + tangent.y * needleLength * forward * 0.35f);
                const auto end = D2D1::Point2F(
                    base.x + normal.x * side * needleLength * variation + tangent.x * needleLength * forward,
                    base.y + normal.y * side * needleLength * variation + tangent.y * needleLength * forward);
                context->DrawLine(base, middle, darkNeedles.Get(), 0.85f * scale);
                context->DrawLine(middle, end, darkNeedles.Get(), 0.65f * scale);
                auto& brush = (index + needle) % 3 == 0 ? lightNeedles : greenNeedles;
                context->DrawLine(base, middle, brush.Get(), 0.55f * scale);
                context->DrawLine(middle, end, brush.Get(), 0.45f * scale);
                if (side == -1 && index % 4 == 1 && needle == 0) {
                    context->DrawLine(middle, end, frost.Get(), 0.65f * scale);
                }
            }
            if (index % 3 == 0) {
                const auto shootEnd = D2D1::Point2F(
                    base.x + normal.x * side * needleLength * 0.85f + tangent.x * needleLength * 0.45f,
                    base.y + normal.y * side * needleLength * 0.85f + tangent.y * needleLength * 0.45f);
                context->DrawLine(base, shootEnd, greenNeedles.Get(), 0.65f * scale);
            }
        }
    }
    context->SetTransform(previousTransform);
}
