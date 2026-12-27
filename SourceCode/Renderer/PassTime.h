#pragma once

#include "Core/Time/Clock.h"

#include <string>

namespace SmallCaliber::Renderer
{
    // How long the video card worked on one pass of a frame, see RenderGraph.
    struct PassTime
    {
        std::string name;
        Core::Duration time{};

        bool operator==(const PassTime&) const = default;
    };
}
