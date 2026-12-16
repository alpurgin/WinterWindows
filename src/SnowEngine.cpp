#include "SnowEngine.h"

#include <d2d1helper.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr float Pi = std::numbers::pi_v<float>;

float Random(std::mt19937& random, float minimum, float maximum) {
    return std::uniform_real_distribution<float>(minimum, maximum)(random);
}
}

SnowEngine::SnowEngine() : random_(std::random_device{}()) {
}

void SnowEngine::Reset(const MonitorInfo& monitor) {
    monitor_ = monitor;
    particles_.clear();
    caps_.clear();
    spawnAccumulator_ = 0;
    cursorValid_ = false;
}

void SnowEngine::Spawn(float width, const Settings&) {
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;
    Particle particle;
    particle.x = Random(random_, -20.0f, width + 20.0f);
    particle.y = Random(random_, -70.0f, -4.0f);
    particle.previousY = particle.y;
    particle.speed = Random(random_, 38.0f, 92.0f) * scale;
    particle.drift = Random(random_, -9.0f, 9.0f) * scale;
    particle.size = Random(random_, 1.4f, 4.2f) * scale;
    particle.rotation = Random(random_, 0.0f, 2.0f * Pi);
    particle.spin = Random(random_, -0.8f, 0.8f);
    particle.phase = Random(random_, 0.0f, 2.0f * Pi);
    particle.opacity = Random(random_, 0.45f, 0.95f);
    particle.sprite = std::uniform_int_distribution<int>(0, 2)(random_);
    particles_.push_back(particle);
}

SnowEngine::SnowCap& SnowEngine::GetCap(const SurfaceTarget& target, double nowSeconds) {
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;
    const float width = RectWidth(target.rect);
    const std::size_t count = static_cast<std::size_t>(std::ceil(width / (6.0f * scale))) + 1;
    auto [iterator, inserted] = caps_.try_emplace(target.id);
    SnowCap& cap = iterator->second;
    if (inserted) {
        cap.width = width;
        cap.heights.assign(count, 0.0f);
    } else if (std::abs(cap.width - width) > 0.5f || cap.heights.size() != count) {
        std::vector<float> resized(count, 0.0f);
        if (cap.heights.size() > 1 && count > 1) {
            for (std::size_t index = 0; index < count; ++index) {
                const float oldPosition = static_cast<float>(index) / static_cast<float>(count - 1) * static_cast<float>(cap.heights.size() - 1);
                const auto left = static_cast<std::size_t>(oldPosition);
                const auto right = std::min(left + 1, cap.heights.size() - 1);
                const float fraction = oldPosition - static_cast<float>(left);
                resized[index] = cap.heights[left] * (1.0f - fraction) + cap.heights[right] * fraction;
            }
        }
        cap.width = width;
        cap.heights = std::move(resized);
    }
    cap.lastSeen = nowSeconds;
    return cap;
}

float SnowEngine::HeightAt(const SnowCap& cap, float x) const {
    if (cap.heights.empty() || cap.width <= 0) {
        return 0.0f;
    }
    const float position = std::clamp(x / cap.width, 0.0f, 1.0f) * static_cast<float>(cap.heights.size() - 1);
    const auto left = static_cast<std::size_t>(position);
    const auto right = std::min(left + 1, cap.heights.size() - 1);
    const float fraction = position - static_cast<float>(left);
    return cap.heights[left] * (1.0f - fraction) + cap.heights[right] * fraction;
}

void SnowEngine::Deposit(SnowCap& cap, float x, float amount) {
    if (cap.heights.size() < 2 || cap.width <= 0) {
        return;
    }
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;
    const float center = std::clamp(x / cap.width, 0.0f, 1.0f) * static_cast<float>(cap.heights.size() - 1);
    for (std::size_t index = 0; index < cap.heights.size(); ++index) {
        const float distance = std::abs(static_cast<float>(index) - center);
        if (distance <= 1.6f) {
            const float weight = 1.0f - distance / 1.8f;
            cap.heights[index] = std::min(18.0f * scale, cap.heights[index] + amount * std::max(0.0f, weight));
        }
    }
}

void SnowEngine::SweepSnow(const Scene& scene, POINT cursor, float deltaX, float deltaY, float deltaSeconds) {
    const float frameDistance = std::hypot(deltaX, deltaY);
    if (frameDistance < 1.0f || deltaSeconds <= 0.0f) {
        return;
    }
    const float speed = frameDistance / deltaSeconds;
    if (speed < 70.0f) {
        return;
    }
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;
    const float radius = std::clamp(18.0f + speed * 0.012f, 22.0f, 44.0f) * scale;
    const float cursorVelocityX = std::clamp(deltaX / deltaSeconds * 0.22f, -260.0f, 260.0f);
    const float cursorVelocityY = std::clamp(deltaY / deltaSeconds * 0.08f - 70.0f, -140.0f, 40.0f);

    for (const auto& target : scene.targets) {
        auto capIterator = caps_.find(target.id);
        if (capIterator == caps_.end() || capIterator->second.heights.empty()) {
            continue;
        }
        auto& cap = capIterator->second;
        const float baseY = static_cast<float>(target.rect.top);
        if (static_cast<float>(cursor.y) < baseY - 18.0f * scale - radius || static_cast<float>(cursor.y) > baseY + radius) {
            continue;
        }
        float removedTotal = 0.0f;
        for (std::size_t index = 0; index < cap.heights.size(); ++index) {
            const float globalX = static_cast<float>(target.rect.left) + cap.width * static_cast<float>(index) / static_cast<float>(cap.heights.size() - 1);
            const float distance = std::abs(globalX - static_cast<float>(cursor.x));
            if (distance >= radius) {
                continue;
            }
            const bool visible = std::any_of(target.segments.begin(), target.segments.end(), [globalX](const VisibleSegment& segment) {
                return globalX >= segment.left && globalX <= segment.right;
            });
            if (!visible) {
                continue;
            }
            const float falloff = 1.0f - distance / radius;
            const float removed = std::min(cap.heights[index], (8.0f + speed * 0.02f) * falloff * deltaSeconds);
            cap.heights[index] -= removed;
            removedTotal += removed;
        }
        if (removedTotal > 0.12f && particles_.size() < 900) {
            const int count = std::min(4, 1 + static_cast<int>(removedTotal * 0.35f));
            for (int index = 0; index < count; ++index) {
                const float globalX = static_cast<float>(cursor.x) + Random(random_, -radius * 0.35f, radius * 0.35f);
                const float globalY = baseY - HeightAt(cap, globalX - static_cast<float>(target.rect.left)) - 2.0f * scale;
                SpawnSwept(globalX, globalY, cursorVelocityX, cursorVelocityY);
            }
        }
    }
}

void SnowEngine::SpawnSwept(float globalX, float globalY, float velocityX, float velocityY) {
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;
    Particle particle;
    particle.x = globalX - static_cast<float>(monitor_.bounds.left);
    particle.y = globalY - static_cast<float>(monitor_.bounds.top);
    particle.previousY = particle.y;
    particle.size = Random(random_, 1.8f, 3.8f) * scale;
    particle.rotation = Random(random_, 0.0f, 2.0f * Pi);
    particle.spin = Random(random_, -3.0f, 3.0f);
    particle.opacity = Random(random_, 0.65f, 0.95f);
    particle.velocityX = velocityX * scale + Random(random_, -35.0f, 35.0f) * scale;
    particle.velocityY = velocityY * scale + Random(random_, -30.0f, 20.0f) * scale;
    particle.swept = true;
    particle.sprite = std::uniform_int_distribution<int>(0, 1)(random_);
    particles_.push_back(particle);
}

void SnowEngine::Update(float deltaSeconds, double nowSeconds, const Scene& scene, const Settings& settings, bool reducedMotion) {
    if (scene.monitor.handle != monitor_.handle) {
        Reset(scene.monitor);
    }
    const float delta = std::min(deltaSeconds, 0.05f);
    elapsed_ += delta;
    const float width = RectWidth(scene.monitor.bounds);
    const float height = RectHeight(scene.monitor.bounds);
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;

    for (const auto& target : scene.targets) {
        GetCap(target, nowSeconds);
    }
    for (auto iterator = caps_.begin(); iterator != caps_.end();) {
        const float melt = std::exp(-delta * 0.018f);
        for (float& value : iterator->second.heights) {
            value *= melt;
        }
        if (nowSeconds - iterator->second.lastSeen > 5.0) {
            iterator = caps_.erase(iterator);
        } else {
            ++iterator;
        }
    }

    POINT cursor{};
    if (settings.cursorSweep && GetCursorPos(&cursor) && PtInRect(&scene.monitor.bounds, cursor)) {
        if (cursorValid_) {
            SweepSnow(scene, cursor, static_cast<float>(cursor.x - cursor_.x), static_cast<float>(cursor.y - cursor_.y), delta);
        }
        cursor_ = cursor;
        cursorValid_ = true;
    } else {
        cursorValid_ = false;
    }

    const float motionFactor = reducedMotion ? 0.55f : 1.0f;
    const float spawnRate = 42.0f * settings.snowIntensity * (width / 1920.0f) * motionFactor;
    const std::size_t maximumParticles = static_cast<std::size_t>(620.0f * std::max(0.15f, settings.snowIntensity) * (width / 1920.0f));
    spawnAccumulator_ += spawnRate * delta;
    while (spawnAccumulator_ >= 1.0f && particles_.size() < maximumParticles) {
        Spawn(width, settings);
        --spawnAccumulator_;
    }
    if (settings.snowIntensity <= 0.001f) {
        spawnAccumulator_ = 0;
    }

    const float gust = std::sin(static_cast<float>(elapsed_) * 0.31f) * 24.0f * settings.wind * scale;
    std::size_t index = 0;
    while (index < particles_.size()) {
        Particle& particle = particles_[index];
        particle.previousY = particle.y;
        if (particle.swept) {
            particle.velocityY += 190.0f * scale * delta;
            particle.x += particle.velocityX * delta;
            particle.y += particle.velocityY * delta;
        } else {
            const float sway = std::sin(static_cast<float>(elapsed_) * 1.2f + particle.phase) * 13.0f * scale;
            particle.x += (particle.drift + sway + gust) * delta;
            particle.y += particle.speed * motionFactor * delta;
            if (particle.x < -30.0f) {
                particle.x = width + 29.0f;
            } else if (particle.x > width + 30.0f) {
                particle.x = -29.0f;
            }
        }
        particle.rotation += particle.spin * delta;

        bool settled = false;
        const float globalX = static_cast<float>(scene.monitor.bounds.left) + particle.x;
        const float previousGlobalY = static_cast<float>(scene.monitor.bounds.top) + particle.previousY;
        const float globalY = static_cast<float>(scene.monitor.bounds.top) + particle.y;
        for (const auto& target : scene.targets) {
            auto capIterator = caps_.find(target.id);
            if (capIterator == caps_.end()) {
                continue;
            }
            auto& cap = capIterator->second;
            const float relativeX = globalX - static_cast<float>(target.rect.left);
            const float surfaceY = static_cast<float>(target.rect.top) - HeightAt(cap, relativeX);
            if (previousGlobalY > surfaceY || globalY < surfaceY) {
                continue;
            }
            const bool onVisibleSegment = std::any_of(target.segments.begin(), target.segments.end(), [globalX](const VisibleSegment& segment) {
                return globalX >= segment.left && globalX <= segment.right;
            });
            if (onVisibleSegment) {
                Deposit(cap, relativeX, particle.size * 0.085f * settings.accumulation);
                settled = true;
                break;
            }
        }
        const bool outside = particle.swept && (particle.x < -80.0f || particle.x > width + 80.0f);
        if (settled || outside || particle.y > height + 30.0f) {
            particles_[index] = particles_.back();
            particles_.pop_back();
        } else {
            ++index;
        }
    }
}

void SnowEngine::Draw(ID2D1DeviceContext* context, const Scene& scene, const Settings& settings, double) {
    for (const auto& particle : particles_) {
        const auto transform = D2D1::Matrix3x2F::Rotation(particle.rotation * 180.0f / Pi) * D2D1::Matrix3x2F::Translation(particle.x, particle.y);
        DrawFlake(context, particle, transform, settings.brightness);
    }
    DrawCaps(context, scene, settings);
}

void SnowEngine::DrawFlake(ID2D1DeviceContext* context, const Particle& particle, const D2D1_MATRIX_3X2_F& transform, float brightness) {
    context->SetTransform(transform);
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush;
    context->CreateSolidColorBrush(D2D1::ColorF(0.94f, 0.98f, 1.0f, particle.opacity * brightness), &brush);
    if (particle.sprite == 0 || particle.size < 2.2f) {
        context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(0, 0), particle.size * 0.55f, particle.size * 0.55f), brush.Get());
    } else {
        const float stroke = std::max(0.65f, particle.size * 0.18f);
        for (int ray = 0; ray < 3; ++ray) {
            const float angle = Pi * static_cast<float>(ray) / 3.0f;
            const float x = std::cos(angle) * particle.size;
            const float y = std::sin(angle) * particle.size;
            context->DrawLine(D2D1::Point2F(-x, -y), D2D1::Point2F(x, y), brush.Get(), stroke);
        }
        if (particle.sprite == 2) {
            context->FillEllipse(D2D1::Ellipse(D2D1::Point2F(0, 0), particle.size * 0.3f, particle.size * 0.3f), brush.Get());
        }
    }
    context->SetTransform(D2D1::Matrix3x2F::Identity());
}

void SnowEngine::DrawCaps(ID2D1DeviceContext* context, const Scene& scene, const Settings& settings) {
    const float scale = static_cast<float>(monitor_.dpi) / 96.0f;
    context->SetTransform(D2D1::Matrix3x2F::Translation(-static_cast<float>(scene.monitor.bounds.left), -static_cast<float>(scene.monitor.bounds.top)));
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> fill;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> edge;
    context->CreateSolidColorBrush(D2D1::ColorF(0.93f, 0.97f, 1.0f, 0.93f * settings.brightness), &fill);
    context->CreateSolidColorBrush(D2D1::ColorF(0.72f, 0.85f, 0.96f, 0.48f * settings.brightness), &edge);
    for (const auto& target : scene.targets) {
        const auto capIterator = caps_.find(target.id);
        if (capIterator == caps_.end()) {
            continue;
        }
        const auto& cap = capIterator->second;
        const float baseY = static_cast<float>(target.rect.top);
        for (const auto& segment : target.segments) {
            std::vector<D2D1_POINT_2F> points;
            const float step = std::max(2.0f, 3.0f * scale);
            for (float x = segment.left; x < segment.right; x += step) {
                const float height = HeightAt(cap, x - static_cast<float>(target.rect.left));
                if (height > 0.08f) {
                    points.push_back(D2D1::Point2F(x, baseY - height));
                }
            }
            const float rightHeight = HeightAt(cap, segment.right - static_cast<float>(target.rect.left));
            if (rightHeight > 0.08f) {
                points.push_back(D2D1::Point2F(segment.right, baseY - rightHeight));
            }
            if (points.size() < 2) {
                continue;
            }
            Microsoft::WRL::ComPtr<ID2D1Factory> factory;
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
            context->GetFactory(&factory);
            if (FAILED(factory->CreatePathGeometry(&geometry)) || FAILED(geometry->Open(&sink))) {
                continue;
            }
            sink->BeginFigure(D2D1::Point2F(segment.left, baseY + 2.0f * scale), D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLines(points.data(), static_cast<UINT32>(points.size()));
            sink->AddLine(D2D1::Point2F(segment.right, baseY + 2.0f * scale));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
            sink->Close();
            context->FillGeometry(geometry.Get(), fill.Get());
            context->DrawLine(D2D1::Point2F(segment.left, baseY + scale), D2D1::Point2F(segment.right, baseY + scale), edge.Get(), scale);
        }
    }
    context->SetTransform(D2D1::Matrix3x2F::Identity());
}

std::size_t SnowEngine::ParticleCount() const {
    return particles_.size();
}
