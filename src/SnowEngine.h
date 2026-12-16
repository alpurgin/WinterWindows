#pragma once

#include "Models.h"
#include "Settings.h"
#include <d2d1_1.h>
#include <random>
#include <unordered_map>
#include <vector>

class SnowEngine {
public:
    SnowEngine();

    void Reset(const MonitorInfo& monitor);
    void Update(float deltaSeconds, double nowSeconds, const Scene& scene, const Settings& settings, bool reducedMotion);
    void Draw(ID2D1DeviceContext* context, const Scene& scene, const Settings& settings, double nowSeconds);
    std::size_t ParticleCount() const;

private:
    struct Particle {
        float x{};
        float y{};
        float previousY{};
        float speed{};
        float drift{};
        float size{};
        float rotation{};
        float spin{};
        float phase{};
        float opacity{};
        float velocityX{};
        float velocityY{};
        bool swept{};
        int sprite{};
    };

    struct SnowCap {
        float width{};
        std::vector<float> heights;
        double lastSeen{};
    };

    void Spawn(float width, const Settings& settings);
    SnowCap& GetCap(const SurfaceTarget& target, double nowSeconds);
    float HeightAt(const SnowCap& cap, float x) const;
    void Deposit(SnowCap& cap, float x, float amount);
    void SweepSnow(const Scene& scene, POINT cursor, float deltaX, float deltaY, float deltaSeconds);
    void SpawnSwept(float globalX, float globalY, float velocityX, float velocityY);
    void DrawCaps(ID2D1DeviceContext* context, const Scene& scene, const Settings& settings);
    void DrawFlake(ID2D1DeviceContext* context, const Particle& particle, const D2D1_MATRIX_3X2_F& transform, float brightness);

    MonitorInfo monitor_{};
    std::vector<Particle> particles_;
    std::unordered_map<std::intptr_t, SnowCap> caps_;
    std::mt19937 random_;
    float spawnAccumulator_{};
    double elapsed_{};
    POINT cursor_{};
    bool cursorValid_{};
};
