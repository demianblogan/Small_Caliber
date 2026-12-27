#pragma once

#include "Application/FrameMeasurements.h"
#include "Platform/DisplayResolutions.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace SmallCaliber
{
    // The computer on which the game was measured. Nothing in it tells whose computer it is.
    struct MeasuredComputer
    {
        std::string videoCard;
        std::string processor;
    };

    struct MeasuredMode
    {
        std::string name;
        std::optional<MeasurementSummary> summary; // Empty if the mode does not work on this computer
        std::uint64_t usedVideoMemory = 0;         // In bytes
        Platform::WindowSize pictureSize;

        // Another program was in front, and Windows may have slowed the game down.
        bool wasFocusLost = false;
    };

    // The text of the report, for people.
    [[nodiscard]] std::string CreateMeasurementReport(const MeasuredComputer& computer, const std::vector<MeasuredMode>& modes,
                                                      bool isFinished);
}
