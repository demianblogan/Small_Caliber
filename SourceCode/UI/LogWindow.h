#pragma once

#include "Core/Logging/Log.h"
#include "Core/Logging/LogHistory.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace SmallCaliber::UI
{
    // How the log is shown in the game.
    struct LogWindowSettings
    {
        static constexpr int MinOpacity = 20; // Below this, the text is hard to read
        static constexpr int MaxOpacity = 100;
        static constexpr int MinHeight = 15;
        static constexpr int MaxHeight = 90;

        bool isVisible = false;
        bool isAutoScrollOn = true;
        int opacity = 85; // In percent
        int height = 40;  // In percent of the height of the picture

        // What is filtered out, by the numbers of the values.
        std::array<bool, Core::LogLevelNames.size()> hiddenLevels{};
        std::array<bool, Core::LogCategoryNames.size()> hiddenCategories{};

        bool operator==(const LogWindowSettings&) const = default;
    };

    // The log as a strip along the lower edge of the picture. The developer knows it as the "Console".
    class LogWindow
    {
    public:
        // Called between Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(LogWindowSettings& settings, Core::LogHistory& history);

    private:
        void DrawEntries(const LogWindowSettings& settings, const Core::LogHistory& history);

        std::uint64_t m_seenCount = 0;           // LogHistory::GetAddedCount() at the last drawing
        int m_framesToScroll = 0;                // How many frames more the window scrolls to the end
        std::vector<std::size_t> m_shownEntries; // Kept between frames, so that its memory is used again
    };
}
