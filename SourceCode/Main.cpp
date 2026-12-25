#include "Application/Application.h"
#include "Core/BuildConfiguration.h"
#include "Core/Logging/Log.h"
#include "Core/Version.h"
#include "Platform/ExecutableDirectory.h"

int main()
{
    using namespace SmallCaliber;
    using namespace SmallCaliber::Core;

    Log::Initialize(LogSettings{
        .filePath = Platform::GetExecutableDirectory() / "SmallCaliber.log",
        .minimumLevel = IsDebugBuild ? LogLevel::Debug : LogLevel::Info,
    });

    Log::Write(LogCategory::Core, LogLevel::Info, "Small Caliber {} ({})", GetGameVersionString(),
               IsDebugBuild ? "Debug" : "Release");

    Application().Run();

    Log::Shutdown();
}
