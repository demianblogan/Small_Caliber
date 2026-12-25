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

        // Written as the name, which stays right when the order of the values changes.
        template <typename Enum>
        void ReadEnum(const JSON& object, std::string_view key, std::span<const std::string_view> names, Enum& value)
        {
            const auto found = object.find(key);
            if (found == object.end())
                return;

            const auto name = found->is_string() ? std::ranges::find(names, found->get<std::string>()) : names.end();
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

        JSON ConvertResolution(Platform::WindowSize size)
        {
            if (size == Platform::WindowSize{})
                return nullptr;

            return JSON{{"width", size.width}, {"height", size.height}};
        }
    }

    std::string ConvertToJSON(const DisplaySettings& settings)
    {
        const JSON root{
            {"display",
             {
                 {"screen_mode", Platform::ScreenModeNames[static_cast<std::size_t>(settings.screenMode)]},
                 {"windowed_resolution", ConvertResolution(settings.windowedResolution)},
                 {"borderless_resolution", ConvertResolution(settings.borderlessResolution)},
                 {"is_vsync_on", settings.isVSyncOn},
                 {"fps_limit", settings.FPSLimit},
                 {"show_performance", PerformanceDisplayNames[static_cast<std::size_t>(settings.performanceDisplay)]},
                 {"console_scale_percent", settings.consoleScale},
             }},
        };

        constexpr int Indent = 4;

        return root.dump(Indent) + '\n';
    }

    std::expected<DisplaySettings, std::string> ParseSettings(std::string_view JSONText)
    {
        // Without exceptions: a text that is not JSON gives a "discarded" value.
        const JSON root = JSON::parse(JSONText, nullptr, false);
        if (!root.is_object())
            return std::unexpected("The settings are not valid JSON");

        DisplaySettings settings;
        const auto display = root.find("display");
        if (display == root.end() || !display->is_object())
            return settings;

        ReadEnum(*display, "screen_mode", Platform::ScreenModeNames, settings.screenMode);
        ReadResolution(*display, "windowed_resolution", settings.windowedResolution);
        ReadResolution(*display, "borderless_resolution", settings.borderlessResolution);
        ReadFlag(*display, "is_vsync_on", settings.isVSyncOn);
        ReadEnum(*display, "show_performance", PerformanceDisplayNames, settings.performanceDisplay);

        if (const auto limit = ReadNumber(*display, "fps_limit", 0, MaxFPSLimit); limit == 0 || limit >= MinFPSLimit)
            settings.FPSLimit = *limit;
        else if (display->contains("fps_limit"))
            WarnAboutValue("fps_limit");

        if (const auto scale = ReadNumber(*display, "console_scale_percent", MinConsoleScale, MaxConsoleScale);
            scale.has_value())
            settings.consoleScale = *scale;
        else if (display->contains("console_scale_percent"))
            WarnAboutValue("console_scale_percent");

        return settings;
    }

    SettingsFile::SettingsFile(std::filesystem::path path)
        : m_path(std::move(path))
    {}

    DisplaySettings SettingsFile::Load()
    {
        std::error_code error;
        if (m_path.empty() || !std::filesystem::exists(m_path, error))
        {
            Log::Write(LogCategory::UI, LogLevel::Info, "There is no settings file yet");
            return DisplaySettings{};
        }

        const std::expected<DisplaySettings, std::string> settings = ReadTextFile(m_path).and_then(ParseSettings);
        if (settings.has_value())
            Log::Write(LogCategory::UI, LogLevel::Info, "Settings: {}", ConvertToUTF8(m_path));
        else
            Log::Write(LogCategory::UI, LogLevel::Warning, "{}: {}", ConvertToUTF8(m_path), settings.error());

        m_savedSettings = settings.value_or(DisplaySettings{});

        return *m_savedSettings;
    }

    void SettingsFile::SaveIfChanged(const DisplaySettings& settings)
    {
        if (m_path.empty() || settings == m_savedSettings)
            return;

        // Remembered even if the writing fails: trying again in every frame would not help.
        m_savedSettings = settings;

        if (const auto written = WriteTextFile(m_path, ConvertToJSON(settings)); !written.has_value())
            Log::Write(LogCategory::UI, LogLevel::Warning, "The settings are not saved: {}", written.error());
    }
}
