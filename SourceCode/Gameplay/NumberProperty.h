#pragma once

#include <string_view>

namespace SmallCaliber::Gameplay
{
    // One number of a tank: how it is written to a file and which values make sense.
    template <typename Numbers>
    struct NumberProperty
    {
        std::string_view key;
        float Numbers::* value = nullptr;
        float min = 0.0f;
        float max = 0.0f;

        // The files and the windows for us show the value divided by this: angles are in degrees there, shares in percent.
        float unit = 1.0f;
    };
}
