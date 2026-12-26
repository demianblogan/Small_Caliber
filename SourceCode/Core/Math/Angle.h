#pragma once

namespace SmallCaliber::Core
{
    // The shortest turn from one direction to another, in radians: from -pi to pi, positive is counter-clockwise. The
    // directions may be any numbers, also after many full turns.
    [[nodiscard]] float CalculateTurn(float from, float to) noexcept;
}
