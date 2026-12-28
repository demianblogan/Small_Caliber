#include "Renderer/Wind.h"

#include <glm/common.hpp>
#include <glm/ext/vector_double2.hpp>

namespace SmallCaliber::Renderer
{
    WindState CalculateWind(double secondsSinceStart)
    {
        // About the direction of the clouds.
        constexpr glm::dvec2 Direction(0.92, 0.39);

        // In meters per second.
        constexpr double LargeGustSpeed = 4.7;
        constexpr double SmallGustSpeed = 3.3;

        // How many meters the texture covers. The same numbers are in GrassShape.hlsli.
        constexpr double LargeGustLength = 110.0;
        constexpr double SmallGustLength = 43.0;

        // Only the part behind the point stays: large numbers would make the movement rough after some hours.
        return WindState{
            .largeGusts = glm::vec2(glm::fract(Direction * (secondsSinceStart * LargeGustSpeed / LargeGustLength))),
            .smallGusts = glm::vec2(glm::fract(Direction * (secondsSinceStart * SmallGustSpeed / SmallGustLength))),
            .time = static_cast<float>(secondsSinceStart),
        };
    }
}
