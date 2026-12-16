#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core3d/UiScaleSettings.h"

#include "core3d/JsonFileIO.h"
#include "core3d/PathUtils.h"
#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>

namespace Core3D {

namespace {

constexpr int kSettingsSchemaVersion = 1;
constexpr const wchar_t* kSettingsFileName = L"editor_ui_settings.json";

float SanitizeFiniteFloat(float value, float fallback, float minVal, float maxVal) noexcept {
    if (!std::isfinite(value)) {
        return fallback;
    }
    return std::clamp(value, minVal, maxVal);
}

} // namespace

UiScaleSettings UiScaleSettings::Sanitized() const noexcept {
    UiScaleSettings result;
    const float clampedScale = SanitizeFiniteFloat(uiScale, kDefaultUiScale, kMinUiScale, kMaxUiScale);
    result.uiScale = std::round(clampedScale * 100.0f) / 100.0f;
    return result;
}

bool UiScaleSettings::NearlyEquals(const UiScaleSettings& other) const noexcept {
    return std::fabs(uiScale - other.uiScale) < 0.001f;
}

std::filesystem::path GetUiScaleSettingsPath() {
    const std::filesystem::path exeDir = PathUtils::GetExecutableDirectory();
    if (exeDir.empty()) {
        return std::filesystem::path(kSettingsFileName);
    }
    return exeDir / kSettingsFileName;
}

UiScaleSettings LoadUiScaleSettings() {
    UiScaleSettings settings{};
    nlohmann::json root;
    if (!JsonFileIO::ReadJsonFile(GetUiScaleSettingsPath(), root) || !root.is_object()) {
        return settings;
    }

    try {
        if (root.contains("uiScale") && root["uiScale"].is_number()) {
            settings.uiScale = root["uiScale"].get<float>();
        }
    }
    catch (...) {
        return UiScaleSettings{};
    }

    return settings.Sanitized();
}

bool SaveUiScaleSettings(const UiScaleSettings& settings) {
    const UiScaleSettings clean = settings.Sanitized();
    nlohmann::json root = {
        { "version", kSettingsSchemaVersion },
        { "uiScale", clean.uiScale }
    };

    JsonFileIO::WriteOptions opts{};
    opts.indent = 2;
    opts.createParentDirs = true;
    return JsonFileIO::WriteJsonFile(GetUiScaleSettingsPath(), root, opts);
}

} // namespace Core3D
