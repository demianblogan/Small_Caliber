#pragma once

#include "Core/Time/Clock.h"

#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // How long the video card worked on one pass of a frame, see RenderGraph.
    struct PassTime
    {
        std::string name;
        Core::Duration time{};

        bool operator==(const PassTime&) const = default;
    };

    // Adds the times to the sums of the passes with the same names. A name that is new goes to the end.
    void AddPassTimes(std::vector<PassTime>& sums, std::span<const PassTime> passes);

    // From the sums of so many frames.
    [[nodiscard]] std::vector<PassTime> CalculateAverages(std::vector<PassTime> sums, int frameCount);
}
