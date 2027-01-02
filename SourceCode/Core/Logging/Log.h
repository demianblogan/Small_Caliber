#pragma once

#include <array>
#include <filesystem>
#include <format>
#include <string_view>
#include <utility>

namespace SmallCaliber::Core
{
    class LogHistory;

    // From the least to the most important. Messages below LogSettings::minimumLevel are not written.
    enum class LogLevel
    {
        Trace,    // Details of one system, often every frame
        Debug,    // Useful to the developer, not every frame
        Info,     // Important normal events: a short history of the run
        Warning,  // Something went wrong, but the game handled it
        Error,    // An operation failed, the game keeps running
        Critical, // The game cannot continue
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 6> LogLevelNames{"trace", "debug", "info", "warning", "error", "critical"};

    // The module a message comes from. A new module adds its own value.
    enum class LogCategory
    {
        Audio,
        Core,
        Gameplay,
        Input,
        Platform,
        Renderer,
        UI,
    };

    // In the order of the values.
    inline constexpr std::array<std::string_view, 7> LogCategoryNames{"Audio",    "Core",     "Gameplay", "Input",
                                                                      "Platform", "Renderer", "UI"};

    struct LogSettings
    {
        std::filesystem::path filePath;
        LogLevel minimumLevel = LogLevel::Info;

        // Gets every message, too, and must live until Shutdown(). nullptr if it is not needed.
        LogHistory* history = nullptr;
    };
}

// Used by the template Log::Write, not to be called directly.
namespace SmallCaliber::Core::Log::Internal
{
    [[nodiscard]] bool IsLevelEnabled(LogLevel level) noexcept;

    void WriteMessage(LogCategory category, LogLevel level, std::string_view message);
}

// The log of the whole game: a file, the history that the game shows itself and, under a debugger, the Output window of
// Visual Studio.
// Write() may be called from any thread, Initialize() and Shutdown() only while no other thread writes.
// Messages written before Initialize() or after Shutdown() are ignored.
namespace SmallCaliber::Core::Log
{
    // Starts with an empty file. If the file cannot be opened, the game runs without it. A second call starts anew.
    void Initialize(const LogSettings& settings);

    // Writes everything that is still in memory and closes the file.
    void Shutdown();

    // The format string is checked at compile time. A message of a disabled level is not even formatted.
    template <typename... Arguments>
    void Write(LogCategory category, LogLevel level, std::format_string<Arguments...> format, Arguments&&... arguments)
    {
        if (Internal::IsLevelEnabled(level))
            Internal::WriteMessage(category, level, std::format(format, std::forward<Arguments>(arguments)...));
    }
}
