#pragma once

#include <string>

namespace SmallCaliber::Platform
{
    // As the processor calls itself, for example "11th Gen Intel(R) Core(TM) i3-1115G4 @ 3.00GHz".
    [[nodiscard]] std::string GetProcessorName();
}
