#pragma once

#include <glm/vec2.hpp>

namespace SmallCaliber::Renderer
{
    // The gusts that run over the meadow are seen as waves in the grass. Two patterns of different size move at different
    // speeds, so the waves change all the time. Both are read from the spots of the ground, see Wind.hlsli. Trees and bushes
    // bend in the same gusts.
    struct WindState
    {
        // How far the patterns have moved, as a part of the texture, from 0 to 1.
        glm::vec2 largeGusts{0.0f};
        glm::vec2 smallGusts{0.0f};

        // In seconds. Every blade trembles by itself.
        float time = 0.0f;
    };

    [[nodiscard]] WindState CalculateWind(double secondsSinceStart);
}
