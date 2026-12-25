#include "Application/Application.h"
#include "Core/BuildConfiguration.h"
#include "Core/Logging/Log.h"
#include "Core/Version.h"
#include "Platform/ErrorDialog.h"
#include "Platform/ExecutableDirectory.h"

#include <expected>
#include <string>

namespace
{
    using namespace SmallCaliber;
    using namespace SmallCaliber::Core;

    // A function of its own, so that the application is destroyed while the log still works.
    std::expected<void, std::string> RunApplication()
    {
        std::expected<Application, std::string> application = Application::Create();
        if (!application.has_value())
            return std::unexpected(application.error());

        return application->Run();
    }
}

int main()
{
    Log::Initialize(LogSettings{
        .filePath = Platform::GetExecutableDirectory() / "SmallCaliber.log",
        .minimumLevel = IsDebugBuild ? LogLevel::Debug : LogLevel::Info,
        .isConsoleEnabled = IsDebugBuild,
    });
    Log::Write(LogCategory::Core, LogLevel::Info, "Small Caliber {} ({})", GetGameVersionString(),
               IsDebugBuild ? "Debug" : "Release");

    const std::expected<void, std::string> result = RunApplication();
    if (!result.has_value())
    {
        // The window is closed by now, so it does not cover the message.
        Log::Write(LogCategory::Core, LogLevel::Critical, "{}", result.error());
        Platform::ShowErrorDialog(result.error());
    }

    Log::Shutdown();

    return result.has_value() ? 0 : 1;
}
