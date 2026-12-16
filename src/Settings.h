#pragma once

#include <filesystem>
#include <string>

struct Settings {
    float snowIntensity{0.75f};
    float wind{0.35f};
    float accumulation{0.65f};
    float brightness{0.85f};
    int frameRate{30};
    bool garlands{true};
    bool branches{true};
    bool paused{false};
    bool autoStart{false};
    bool colorLights{true};
    bool blinkingLights{true};
    bool cursorSweep{true};
    bool activeWindowOnly{false};
    bool reduceOnBattery{true};

    void Clamp();
};

class SettingsStore {
public:
    SettingsStore();
    Settings Load() const;
    void Save(const Settings& settings) const;
    const std::filesystem::path& Directory() const;

private:
    std::filesystem::path directory_;
    std::filesystem::path file_;
};

void SetAutoStart(bool enabled);
