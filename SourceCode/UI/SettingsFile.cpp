#include "UI/SettingsFile.h"

#include "Core/Files/Path.h"
#include "Core/Files/TextFile.h"
#include "Core/Logging/Log.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <system_error>
#include <utility>

namespace SmallCaliber::UI
{
    using namespace Core;

    // Writes the keys in our order and not by the alphabet.
    using JSON = nlohmann::ordered_json;

    namespace
    {
        constexpr int MinFPSLimit = 10;
        constexpr int MaxFPSLimit = 1000;
        constexpr int MinConsoleScale = 50;
        constexpr int MaxConsoleScale = 300;

        void WarnAboutValue(std::string_view key)
        {
            Log::Write(LogCategory::UI, LogLevel::Warning, "The setting \"{}\" makes no sense, the default is used", key);
        }

        // Empty if the value is missing, is not a whole number or is outside of the range.
        std::optional<int> ReadNumber(const JSON& object, std::string_view key, int min, int max)
        {
            const auto found = object.find(key);
            if (found == object.end() || !found->is_number_integer())
                return std::nullopt;

            const auto number = found->get<std::int64_t>();
            if (number < min || number > max)
                return std::nullopt;

            return static_cast<int>(number);
        }

        // The functions below change the value only if there is a good one in the file.

        void ReadFlag(const JSON& object, std::string_view key, bool& value)
        {
            const auto found = object.find(key);
            if (found == object.end())
                return;

            if (found->is_boolean())
                value = found->get<bool>();
            else
                WarnAboutValue(key);
        }

        void ReadNumberInRange(const JSON& object, std::string_view key, int min, int max, int& value)
        {
            if (const std::optional<int> number = ReadNumber(object, key, min, max); number.has_value())
                value = *number;
            else if (object.contains(key))
                WarnAboutValue(key);
        }

        // Written as the name, which stays right when the order of the values changes.
        template <typename Enum>
        void ReadEnum(const JSON& object, std::string_view key, std::span<const std::string_view> names, Enum& value)
        {
            const auto found = object.find(key);
            if (found == object.end())
                return;

            // Older versions wrote some names with other capitals, such as "FPS Only".
            const auto isEqual = [](std::string_view left, std::string_view right)
            {
                const auto makeSmall = [](char letter)
                { return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter; };
                return std::ranges::equal(left, right, {}, makeSmall, makeSmall);
            };
            const auto name = found->is_string()
                                  ? std::ranges::find_if(names, [&](std::string_view wanted)
                                                         { return isEqual(wanted, found->get_ref<const std::string&>()); })
                                  : names.end();
            if (name != names.end())
                value = static_cast<Enum>(name - names.begin());
            else
                WarnAboutValue(key);
        }

        // null means that nothing has been chosen yet. Whether the monitor has this size is checked when it is used.
        void ReadResolution(const JSON& object, std::string_view key, Platform::WindowSize& value)
        {
            const auto found = object.find(key);
            if (found == object.end() || found->is_null())
                return;

            constexpr int MaxSize = 16'384; // The largest picture of Direct3D 12
            if (found->is_object())
            {
                const std::optional<int> width = ReadNumber(*found, "width", 1, MaxSize);
                const std::optional<int> height = ReadNumber(*found, "height", 1, MaxSize);
                if (width.has_value() && height.has_value())
                {
                    value = Platform::WindowSize{.width = *width, .height = *height};
                    return;
                }
            }

            WarnAboutValue(key);
        }

        // Reads a list of names. Names that do not exist any more are skipped.
        void ReadChosenNames(const JSON& object, std::string_view key, std::span<const std::string_view> names,
                             std::span<bool> isChosen)
        {
            const auto found = object.find(key);
            if (found == object.end())
                return;

            if (!found->is_array())
            {
                WarnAboutValue(key);
                return;
            }

            for (std::size_t index = 0; index < names.size(); ++index)
                isChosen[index] = std::ranges::contains(*found, JSON(names[index]));
        }

        void ReadDisplaySettings(const JSON& object, DisplaySettings& settings)
        {
            ReadEnum(object, "screen_mode", Platform::ScreenModeNames, settings.screenMode);
            ReadResolution(object, "windowed_resolution", settings.windowedResolution);
            ReadFlag(object, "is_vsync_on", settings.isVSyncOn);
            ReadEnum(object, "show_performance", PerformanceDisplayNames, settings.performanceDisplay);
            ReadNumberInRange(object, "console_scale_percent", MinConsoleScale, MaxConsoleScale, settings.consoleScale);

            if (const auto limit = ReadNumber(object, "fps_limit", 0, MaxFPSLimit); limit == 0 || limit >= MinFPSLimit)
                settings.FPSLimit = *limit;
            else if (object.contains("fps_limit"))
                WarnAboutValue("fps_limit");
        }

        void ReadGraphicsSettings(const JSON& object, GraphicsSettings& settings)
        {
            ReadEnum(object, "anti_aliasing", Renderer::AntiAliasingNames, settings.antiAliasing);
            ReadEnum(object, "fsr_quality", Renderer::FSRPresetNames, settings.FSRQuality);
            ReadEnum(object, "dlss_quality", Renderer::DLSSPresetNames, settings.DLSSQuality);
            ReadFlag(object, "is_grass_volumetric", settings.isGrassVolumetric);
        }

        void ReadLightingSettings(const JSON& object, Renderer::LightingSettings& settings)
        {
            ReadFlag(object, "are_shadows_on", settings.areShadowsOn);
            ReadNumberInRange(object, "shadow_softness_percent", 0, Renderer::LightingSettings::MaxShadowSoftness,
                              settings.shadowSoftness);
            ReadFlag(object, "is_occlusion_on", settings.isOcclusionOn);
            ReadNumberInRange(object, "occlusion_strength_percent", 0, Renderer::LightingSettings::MaxOcclusionStrength,
                              settings.occlusionStrength);
            ReadNumberInRange(object, "occlusion_radius_cm", Renderer::LightingSettings::MinOcclusionRadius,
                              Renderer::LightingSettings::MaxOcclusionRadius, settings.occlusionRadius);
        }

        void ReadPostEffectSettings(const JSON& object, Renderer::PostEffectSettings& settings)
        {
            ReadNumberInRange(object, "sharpness_percent", 0, 100, settings.sharpness);
            ReadNumberInRange(object, "sharpness_with_dlss_percent", 0, 100, settings.sharpnessWithDLSS);
            ReadFlag(object, "is_vignette_on", settings.isVignetteOn);
            ReadFlag(object, "is_bloom_on", settings.isBloomOn);
            ReadFlag(object, "is_chromatic_aberration_on", settings.isChromaticAberrationOn);
        }

        void ReadEditorSettings(const JSON& object, EditorSettings& settings)
        {
            ReadNumberInRange(object, "inspector_width_percent", EditorSettings::MinInspectorWidth,
                              EditorSettings::MaxInspectorWidth, settings.inspectorWidth);
            ReadNumberInRange(object, "catalog_height_percent", 0, EditorSettings::MaxCatalogHeight, settings.catalogHeight);
        }

        void ReadGameplaySettings(const JSON& object, GameplaySettings& settings)
        {
            ReadNumberInRange(object, "aim_size_percent", GameplaySettings::MinAimSize, GameplaySettings::MaxAimSize,
                              settings.aimSize);
            ReadFlag(object, "are_damage_numbers_shown", settings.areDamageNumbersShown);
            ReadFlag(object, "are_enemy_bars_shown", settings.areEnemyBarsShown);
            ReadFlag(object, "is_tape_always_visible", settings.isTapeAlwaysVisible);
            ReadFlag(object, "is_aim_assist_on", settings.isAimAssistOn);
            ReadFlag(object, "is_camera_shake_on", settings.isCameraShakeOn);
            ReadFlag(object, "is_camera_following_aim", settings.isCameraFollowingAim);
        }

        void ReadControlSettings(const JSON& object, ControlSettings& settings)
        {
            constexpr int Min = ControlSettings::MinDeadZone;
            constexpr int Max = ControlSettings::MaxDeadZone;
            ReadNumberInRange(object, "left_dead_zone_percent", Min, Max, settings.leftDeadZone);
            ReadNumberInRange(object, "right_dead_zone_percent", Min, Max, settings.rightDeadZone);
        }

        void ReadAudioSettings(const JSON& object, AudioSettings& settings)
        {
            ReadNumberInRange(object, "master_percent", 0, 100, settings.master);
            ReadNumberInRange(object, "effects_percent", 0, 100, settings.effects);
            ReadNumberInRange(object, "ambient_percent", 0, 100, settings.ambient);
            ReadNumberInRange(object, "ui_percent", 0, 100, settings.UI);
            ReadNumberInRange(object, "music_percent", 0, 100, settings.music);
        }

        void ReadLogWindowSettings(const JSON& object, LogWindowSettings& settings)
        {
            ReadFlag(object, "is_visible", settings.isVisible);
            ReadFlag(object, "is_auto_scroll_on", settings.isAutoScrollOn);
            ReadNumberInRange(object, "opacity_percent", LogWindowSettings::MinOpacity, LogWindowSettings::MaxOpacity,
                              settings.opacity);
            ReadNumberInRange(object, "height_percent", LogWindowSettings::MinHeight, LogWindowSettings::MaxHeight,
                              settings.height);
            ReadChosenNames(object, "hidden_levels", LogLevelNames, settings.hiddenLevels);
            ReadChosenNames(object, "hidden_modules", LogCategoryNames, settings.hiddenCategories);
        }

        JSON ConvertResolution(Platform::WindowSize size)
        {
            if (size == Platform::WindowSize{})
                return nullptr;

            return JSON{{"width", size.width}, {"height", size.height}};
        }

        JSON ConvertChosenNames(std::span<const std::string_view> names, std::span<const bool> isChosen)
        {
            JSON list = JSON::array();
            for (std::size_t index = 0; index < names.size(); ++index)
                if (isChosen[index])
                    list.push_back(names[index]);

            return list;
        }
    }

    std::string ConvertToJSON(const Settings& settings)
    {
        const DisplaySettings& display = settings.display;
        const GraphicsSettings& graphics = settings.graphics;
        const LogWindowSettings& logWindow = settings.logWindow;
        const JSON root{
            {"display",
             {
                 {"screen_mode", Platform::ScreenModeNames[static_cast<std::size_t>(display.screenMode)]},
                 {"windowed_resolution", ConvertResolution(display.windowedResolution)},
                 {"is_vsync_on", display.isVSyncOn},
                 {"fps_limit", display.FPSLimit},
                 {"show_performance", PerformanceDisplayNames[static_cast<std::size_t>(display.performanceDisplay)]},
                 {"console_scale_percent", display.consoleScale},
             }},
            {"graphics",
             {
                 {"anti_aliasing", Renderer::AntiAliasingNames[static_cast<std::size_t>(graphics.antiAliasing)]},
                 {"fsr_quality", Renderer::FSRPresetNames[static_cast<std::size_t>(graphics.FSRQuality)]},
                 {"dlss_quality", Renderer::DLSSPresetNames[static_cast<std::size_t>(graphics.DLSSQuality)]},
                 {"is_grass_volumetric", graphics.isGrassVolumetric},
             }},
            {"lighting",
             {
                 {"are_shadows_on", settings.lighting.areShadowsOn},
                 {"shadow_softness_percent", settings.lighting.shadowSoftness},
                 {"is_occlusion_on", settings.lighting.isOcclusionOn},
                 {"occlusion_strength_percent", settings.lighting.occlusionStrength},
                 {"occlusion_radius_cm", settings.lighting.occlusionRadius},
             }},
            {"post_effects",
             {
                 {"sharpness_percent", settings.postEffects.sharpness},
                 {"sharpness_with_dlss_percent", settings.postEffects.sharpnessWithDLSS},
                 {"is_vignette_on", settings.postEffects.isVignetteOn},
                 {"is_bloom_on", settings.postEffects.isBloomOn},
                 {"is_chromatic_aberration_on", settings.postEffects.isChromaticAberrationOn},
             }},
            {"gameplay",
             {
                 {"aim_size_percent", settings.gameplay.aimSize},
                 {"are_damage_numbers_shown", settings.gameplay.areDamageNumbersShown},
                 {"are_enemy_bars_shown", settings.gameplay.areEnemyBarsShown},
                 {"is_tape_always_visible", settings.gameplay.isTapeAlwaysVisible},
                 {"is_aim_assist_on", settings.gameplay.isAimAssistOn},
                 {"is_camera_shake_on", settings.gameplay.isCameraShakeOn},
                 {"is_camera_following_aim", settings.gameplay.isCameraFollowingAim},
             }},
            {"editor",
             {
                 {"inspector_width_percent", settings.editor.inspectorWidth},
                 {"catalog_height_percent", settings.editor.catalogHeight},
             }},
            {"controls",
             {
                 {"left_dead_zone_percent", settings.controls.leftDeadZone},
                 {"right_dead_zone_percent", settings.controls.rightDeadZone},
             }},
            {"audio",
             {
                 {"master_percent", settings.audio.master},
                 {"effects_percent", settings.audio.effects},
                 {"ambient_percent", settings.audio.ambient},
                 {"ui_percent", settings.audio.UI},
                 {"music_percent", settings.audio.music},
             }},
            {"console",
             {
                 {"is_visible", logWindow.isVisible},
                 {"is_auto_scroll_on", logWindow.isAutoScrollOn},
                 {"opacity_percent", logWindow.opacity},
                 {"height_percent", logWindow.height},
                 {"hidden_levels", ConvertChosenNames(LogLevelNames, logWindow.hiddenLevels)},
                 {"hidden_modules", ConvertChosenNames(LogCategoryNames, logWindow.hiddenCategories)},
             }},
        };

        constexpr int Indent = 4;

        return root.dump(Indent) + '\n';
    }

    std::expected<Settings, std::string> ParseSettings(std::string_view JSONText)
    {
        // Without exceptions: a text that is not JSON gives a "discarded" value.
        const JSON root = JSON::parse(JSONText, nullptr, false);
        if (!root.is_object())
            return std::unexpected("The settings are not valid JSON");

        Settings settings;
        if (const auto display = root.find("display"); display != root.end() && display->is_object())
        {
            ReadDisplaySettings(*display, settings.display);
            ReadGraphicsSettings(*display, settings.graphics); // Up to 0.3 the anti-aliasing was there
        }
        if (const auto graphics = root.find("graphics"); graphics != root.end() && graphics->is_object())
            ReadGraphicsSettings(*graphics, settings.graphics);
        if (const auto lighting = root.find("lighting"); lighting != root.end() && lighting->is_object())
            ReadLightingSettings(*lighting, settings.lighting);
        if (const auto postEffects = root.find("post_effects"); postEffects != root.end() && postEffects->is_object())
            ReadPostEffectSettings(*postEffects, settings.postEffects);
        if (const auto gameplay = root.find("gameplay"); gameplay != root.end() && gameplay->is_object())
            ReadGameplaySettings(*gameplay, settings.gameplay);
        if (const auto editor = root.find("editor"); editor != root.end() && editor->is_object())
            ReadEditorSettings(*editor, settings.editor);
        if (const auto controls = root.find("controls"); controls != root.end() && controls->is_object())
            ReadControlSettings(*controls, settings.controls);
        if (const auto audio = root.find("audio"); audio != root.end() && audio->is_object())
            ReadAudioSettings(*audio, settings.audio);
        if (const auto console = root.find("console"); console != root.end() && console->is_object())
            ReadLogWindowSettings(*console, settings.logWindow);

        return settings;
    }

    SettingsFile::SettingsFile(std::filesystem::path path)
        : m_path(std::move(path))
    {}

    Settings SettingsFile::Load()
    {
        std::error_code error;
        if (m_path.empty() || !std::filesystem::exists(m_path, error))
        {
            Log::Write(LogCategory::UI, LogLevel::Info, "There is no settings file yet");
            return Settings{};
        }

        const std::expected<Settings, std::string> settings = ReadTextFile(m_path).and_then(ParseSettings);
        if (settings.has_value())
            Log::Write(LogCategory::UI, LogLevel::Info, "Settings: {}", ConvertToUTF8(m_path));
        else
            Log::Write(LogCategory::UI, LogLevel::Warning, "{}: {}", ConvertToUTF8(m_path), settings.error());

        m_savedSettings = settings.value_or(Settings{});

        return *m_savedSettings;
    }

    void SettingsFile::SaveIfChanged(const Settings& settings)
    {
        if (m_path.empty() || settings == m_savedSettings)
            return;

        // Remembered even if the writing fails: trying again in every frame would not help.
        m_savedSettings = settings;

        if (const auto written = WriteTextFile(m_path, ConvertToJSON(settings)); !written.has_value())
            Log::Write(LogCategory::UI, LogLevel::Warning, "The settings are not saved: {}", written.error());
    }
}
