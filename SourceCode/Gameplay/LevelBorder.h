#pragma once

#include "Gameplay/Level.h"

#include <optional>
#include <span>
#include <string>

namespace SmallCaliber::Gameplay
{
    constexpr std::size_t MinCornerCount = 3;

    // Says why a level cannot have this border, or nothing if it can: it needs enough corners, must not cross itself, and
    // neither a tank nor the tape would fit into very short sides and sharp corners.
    [[nodiscard]] std::optional<std::string> FindBorderMistake(std::span<const BorderCorner> border);
}
