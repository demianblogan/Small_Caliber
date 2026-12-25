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
    int RunApplication()
    {
        std::expected<Application, std::string> application = Application::Create();
        if (!application.has_value())
        {
            Log::Write(LogCategory::Core, LogLevel::Critical, "{}", application.error());
            Platform::ShowErrorDialog(application.error());

            return 1;
        }

        application->Run();

        return 0;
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

    const int exitCode = RunApplication();

    Log::Shutdown();

    return exitCode;
}
