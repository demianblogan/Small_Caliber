#include "Application/Application.h"
#include "Application/LaunchOptions.h"
#include "Core/BuildConfiguration.h"
#include "Core/Logging/Log.h"
#include "Core/Logging/LogHistory.h"
#include "Core/Version.h"
#include "Platform/ErrorDialog.h"
#include "Platform/ExecutableDirectory.h"

#include <cstddef>
#include <expected>
#include <span>
#include <string>

namespace
{
    using namespace SmallCaliber;
    using namespace SmallCaliber::Core;

    // A function of its own, so that the application is destroyed while the log still works.
    std::expected<void, std::string> RunApplication(std::span<const wchar_t* const> arguments, LogHistory& logHistory)
    {
        const std::expected<LaunchOptions, std::string> options = ParseLaunchOptions(arguments);
        if (!options.has_value())
            return std::unexpected(options.error());

        std::expected<Application, std::string> application = Application::Create(*options, logHistory);
        if (!application.has_value())
            return std::unexpected(application.error());

        return application->Run();
    }
}

// wmain() and not main(): only wide characters can hold every path of Windows.
int wmain(int argumentCount, wchar_t* arguments[])
{
    LogHistory logHistory;
    Log::Initialize(LogSettings{
        .filePath = Platform::GetExecutableDirectory() / "SmallCaliber.log",
        .minimumLevel = IsDebugBuild ? LogLevel::Debug : LogLevel::Info,
        .history = &logHistory,
    });
    Log::Write(LogCategory::Core, LogLevel::Info, "Small Caliber {} ({})", GetGameVersionString(),
               IsDebugBuild ? "Debug" : "Release");

    const std::expected<void, std::string> result =
        RunApplication(std::span(arguments, static_cast<std::size_t>(argumentCount)).subspan(1), logHistory);
    if (!result.has_value())
    {
        // The window is closed by now, so it does not cover the message.
        Log::Write(LogCategory::Core, LogLevel::Critical, "{}", result.error());
        Platform::ShowErrorDialog(result.error());
    }

    Log::Shutdown();

    return result.has_value() ? 0 : 1;
}
