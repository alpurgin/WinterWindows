#include "Settings.h"

#include <shlobj.h>
#include <algorithm>
#include <fstream>
#include <regex>
#include <system_error>

namespace {
template<typename T>
T ReadNumber(const std::string& text, const char* key, T fallback) {
    const std::regex pattern(std::string("\\\"") + key + "\\\"\\s*:\\s*(-?[0-9]+(?:\\.[0-9]+)?)");
    std::smatch match;
    if (!std::regex_search(text, match, pattern)) {
        return fallback;
    }
    try {
        if constexpr (std::is_same_v<T, int>) {
            return std::stoi(match[1].str());
        }
        return static_cast<T>(std::stof(match[1].str()));
    } catch (...) {
        return fallback;
    }
}

bool ReadBool(const std::string& text, const char* key, bool fallback) {
    const std::regex pattern(std::string("\\\"") + key + "\\\"\\s*:\\s*(true|false)");
    std::smatch match;
    if (std::regex_search(text, match, pattern)) {
        return match[1].str() == "true";
    }
    return fallback;
}
}

void Settings::Clamp() {
    snowIntensity = std::clamp(snowIntensity, 0.0f, 1.5f);
    wind = std::clamp(wind, 0.0f, 1.0f);
    accumulation = std::clamp(accumulation, 0.0f, 1.0f);
    brightness = std::clamp(brightness, 0.25f, 1.0f);
    frameRate = frameRate >= 45 ? 60 : 30;
}

SettingsStore::SettingsStore() {
    PWSTR localAppData = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DEFAULT, nullptr, &localAppData)) && localAppData) {
        directory_ = std::filesystem::path(localAppData) / L"WinterWindows";
        CoTaskMemFree(localAppData);
    } else {
        directory_ = std::filesystem::temp_directory_path() / L"WinterWindows";
    }
    std::error_code error;
    std::filesystem::create_directories(directory_, error);
    file_ = directory_ / L"settings.json";
}

Settings SettingsStore::Load() const {
    Settings settings;
    std::ifstream input(file_, std::ios::binary);
    if (!input) {
        return settings;
    }
    const std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    settings.snowIntensity = ReadNumber(text, "snowIntensity", settings.snowIntensity);
    settings.wind = ReadNumber(text, "wind", settings.wind);
    settings.accumulation = ReadNumber(text, "accumulation", settings.accumulation);
    settings.brightness = ReadNumber(text, "brightness", settings.brightness);
    settings.frameRate = ReadNumber(text, "frameRate", settings.frameRate);
    settings.garlands = ReadBool(text, "garlands", settings.garlands);
    settings.branches = ReadBool(text, "branches", settings.branches);
    settings.paused = ReadBool(text, "paused", settings.paused);
    settings.autoStart = ReadBool(text, "autoStart", settings.autoStart);
    settings.colorLights = ReadBool(text, "colorLights", settings.colorLights);
    settings.blinkingLights = ReadBool(text, "blinkingLights", settings.blinkingLights);
    settings.cursorSweep = ReadBool(text, "cursorSweep", settings.cursorSweep);
    settings.activeWindowOnly = ReadBool(text, "activeWindowOnly", settings.activeWindowOnly);
    settings.reduceOnBattery = ReadBool(text, "reduceOnBattery", settings.reduceOnBattery);
    settings.paused = false;
    settings.Clamp();
    return settings;
}

void SettingsStore::Save(const Settings& settings) const {
    const auto tempFile = directory_ / L"settings.tmp";
    std::ofstream output(tempFile, std::ios::binary | std::ios::trunc);
    if (!output) {
        return;
    }
    output << "{\n"
           << "  \"snowIntensity\": " << settings.snowIntensity << ",\n"
           << "  \"wind\": " << settings.wind << ",\n"
           << "  \"accumulation\": " << settings.accumulation << ",\n"
           << "  \"brightness\": " << settings.brightness << ",\n"
           << "  \"frameRate\": " << settings.frameRate << ",\n"
           << "  \"garlands\": " << (settings.garlands ? "true" : "false") << ",\n"
           << "  \"branches\": " << (settings.branches ? "true" : "false") << ",\n"
           << "  \"paused\": false,\n"
           << "  \"autoStart\": " << (settings.autoStart ? "true" : "false") << ",\n"
           << "  \"colorLights\": " << (settings.colorLights ? "true" : "false") << ",\n"
           << "  \"blinkingLights\": " << (settings.blinkingLights ? "true" : "false") << ",\n"
           << "  \"cursorSweep\": " << (settings.cursorSweep ? "true" : "false") << ",\n"
           << "  \"activeWindowOnly\": " << (settings.activeWindowOnly ? "true" : "false") << ",\n"
           << "  \"reduceOnBattery\": " << (settings.reduceOnBattery ? "true" : "false") << "\n"
           << "}\n";
    output.close();
    MoveFileExW(tempFile.c_str(), file_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}

const std::filesystem::path& SettingsStore::Directory() const {
    return directory_;
}

void SetAutoStart(bool enabled) {
    HKEY key = nullptr;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) {
        return;
    }
    if (enabled) {
        wchar_t path[MAX_PATH]{};
        const DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (length > 0 && length < MAX_PATH) {
            std::wstring command = L"\"" + std::wstring(path, length) + L"\"";
            RegSetValueExW(key, L"WinterWindows", 0, REG_SZ, reinterpret_cast<const BYTE*>(command.c_str()), static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t)));
        }
    } else {
        RegDeleteValueW(key, L"WinterWindows");
    }
    RegCloseKey(key);
}
