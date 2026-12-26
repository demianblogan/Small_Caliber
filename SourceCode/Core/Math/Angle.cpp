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
}
