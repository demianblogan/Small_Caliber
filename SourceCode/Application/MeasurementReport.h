#pragma once

#include "Application/FrameMeasurements.h"
#include "Platform/DisplayResolutions.h"

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber
{
    // The computer on which the game was measured. Nothing in it tells whose computer it is.
    struct MeasuredComputer
    {
        std::string videoCard;
        std::string processor;
    };

    // Where the tank drives and whether it fires.
    struct MeasuredLevel
    {
        std::string name;

        // From the start of the player to the middle of the level, as TankControls::moveDirection. Empty for the route of the
        // test ground, which stays the same in all versions.
        std::optional<glm::vec2> wayToMiddle;

        bool isShooting = false; // The tank fires from the start until it stops
        bool isBattle = false;   // Enemies explode one after the other
        bool isCameraNear = false;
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
    [[nodiscard]] std::string CreateMeasurementReport(const MeasuredComputer& computer, std::string_view levelName,
                                                      const std::vector<MeasuredMode>& modes, bool isFinished);
}
