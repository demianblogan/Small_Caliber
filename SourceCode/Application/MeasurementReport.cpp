#include "Application/MeasurementReport.h"

#include "Core/BuildConfiguration.h"
#include "Core/Version.h"

#include <chrono>
#include <format>

namespace SmallCaliber
{
    namespace
    {
        float ConvertToMilliseconds(Core::Duration duration)
        {
            return std::chrono::duration<float, std::milli>(duration).count();
        }

        std::string DescribeMode(const MeasuredMode& mode)
        {
            if (!mode.summary.has_value())
                return std::format("{:<30} does not work here, see the log\n", mode.name);

            constexpr std::uint64_t Megabyte = 1024 * 1024;
            const MeasurementSummary& summary = *mode.summary;

            return std::format("{:<30} {:>7.1f} {:>7.1f} {:>8.2f} {:>7.2f} {:>7.2f} {:>7}  {} x {}{}\n", mode.name,
                               summary.FPS, summary.slowestFPS, ConvertToMilliseconds(summary.longestFrame),
                               ConvertToMilliseconds(summary.processor), ConvertToMilliseconds(summary.videoCard),
                               mode.usedVideoMemory / Megabyte, mode.pictureSize.width, mode.pictureSize.height,
                               mode.wasFocusLost ? "  (another program was in front)" : "");
        }
    }

    std::string CreateMeasurementReport(const MeasuredComputer& computer, std::string_view levelName,
                                        const std::vector<MeasuredMode>& modes, bool isFinished)
    {
        std::string report =
            std::format("Small Caliber {} ({})\n", Core::GetGameVersionString(), Core::IsDebugBuild ? "Debug" : "Release");
        report += std::format("Video card: {}\n", computer.videoCard);
        report += std::format("Processor:  {}\n", computer.processor);
        report += std::format("Level:      {}\n", levelName);
        report += std::format("Finished:   {}\n\n", isFinished ? "yes" : "no");

        report += "1% low: the FPS of the slowest hundredth of the frames. Longest, CPU and GPU in ms, memory in MB.\n\n";
        report += std::format("{:<30} {:>7} {:>7} {:>8} {:>7} {:>7} {:>7}  {}\n", "Mode", "FPS", "1% low", "Longest", "CPU",
                              "GPU", "Memory", "Picture");
        for (const MeasuredMode& mode : modes)
            report += DescribeMode(mode);

        report += "\nThe time of every pass on the video card, in ms\n";
        for (const MeasuredMode& mode : modes)
        {
            if (!mode.summary.has_value())
                continue;

            report += std::format("\n{}\n", mode.name);
            for (const Renderer::PassTime& pass : mode.summary->passes)
                report += std::format("    {:<26} {:>7.2f}\n", pass.name, ConvertToMilliseconds(pass.time));
        }

        return report;
    }
}
