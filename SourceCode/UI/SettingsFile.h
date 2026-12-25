#pragma once

#include "UI/DisplaySettings.h"

#include <expected>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace SmallCaliber::UI
{
    // The settings as JSON and back. A value that is missing or makes no sense becomes the default one, the others are
    // kept. Returns a message if the text is not JSON at all.
    [[nodiscard]] std::string ConvertToJSON(const DisplaySettings& settings);
    [[nodiscard]] std::expected<DisplaySettings, std::string> ParseSettings(std::string_view JSONText);

    // Keeps the settings between two runs of the game. Problems with the file go to the log; the game goes on.
    class SettingsFile
    {
    public:
        // With an empty path nothing is read or written.
        explicit SettingsFile(std::filesystem::path path);

        // Without a usable file these are the default settings.
        [[nodiscard]] DisplaySettings Load();

        // Called in every frame, writes only when something has changed. A file that could not be understood is replaced
        // then and not before, so that a mistake made by hand can be corrected.
        void SaveIfChanged(const DisplaySettings& settings);

    private:
        std::filesystem::path m_path;
        std::optional<DisplaySettings> m_savedSettings; // Empty if there is no file yet
    };
}
