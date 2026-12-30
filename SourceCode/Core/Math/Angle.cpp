#include "Core/Math/Angle.h"

#include <cmath>
#include <numbers>

namespace SmallCaliber::Core
{
    float CalculateTurn(float from, float to) noexcept
    {
        constexpr float FullTurn = 2.0f * std::numbers::pi_v<float>;

        return std::remainder(to - from, FullTurn);
    }

    glm::vec2 TurnOnGround(glm::vec2 way, float angle) noexcept
    {
        const float sine = std::sin(angle);
        const float cosine = std::cos(angle);

        return glm::vec2(way.x * cosine + way.y * sine, way.y * cosine - way.x * sine);
    }
}
