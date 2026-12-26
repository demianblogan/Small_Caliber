#include "Renderer/SceneLight.h"

#include <glm/trigonometric.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Renderer
{
    glm::vec3 CalculateDirectionToSun(const SunLight& sun)
    {
        const float height =
            glm::radians(std::clamp(sun.heightInDegrees, SunLight::MinHeightInDegrees, SunLight::MaxHeightInDegrees));
        const float heading = glm::radians(sun.headingInDegrees);

        // The far side of the level is at -Z.
        return glm::vec3(std::cos(height) * std::sin(heading), std::sin(height), -std::cos(height) * std::cos(heading));
    }

    glm::vec2 CalculateCloudOffset(double secondsSinceStart)
    {
        // In meters per second. A calm wind: a shadow needs half a minute for the width of the screen.
        constexpr double SpeedX = 1.4;
        constexpr double SpeedZ = 0.5;

        return glm::vec2(std::fmod(secondsSinceStart * SpeedX, double{CloudPatternSize}),
                         std::fmod(secondsSinceStart * SpeedZ, double{CloudPatternSize}));
    }
}
