#pragma once

#include <filesystem>

namespace Core3D {

// Persistent UI display scale and base font size settings.
struct UiScaleSettings {
    static constexpr float kMinUiScale = 0.75f;
    static constexpr float kMaxUiScale = 2.00f;
    static constexpr float kDefaultUiScale = 1.00f;
    static constexpr float kUiScaleStep = 0.10f;

    static constexpr float kMinFontSizePx = 12.0f;
    static constexpr float kMaxFontSizePx = 28.0f;
    static constexpr float kDefaultFontSizePx = 16.0f;

    float uiScale = kDefaultUiScale;
    float fontSizePx = kDefaultFontSizePx;

    UiScaleSettings Sanitized() const noexcept;
    float EffectiveFontSizePx() const noexcept;
    bool NearlyEquals(const UiScaleSettings& other) const noexcept;
};

// Returns `<exe>/editor_ui_settings.json`.
std::filesystem::path GetUiScaleSettingsPath();

// Loads UI scale settings from disk, falling back to defaults on missing or invalid data.
UiScaleSettings LoadUiScaleSettings();

// Persists sanitized UI scale settings to disk.
bool SaveUiScaleSettings(const UiScaleSettings& settings);

} // namespace Core3D

