#pragma once

#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace SmallCaliber::Editor
{
    // A side has the number of the corner where it begins. The results may be no good borders, see FindBorderMistake().
    using Border = std::vector<Gameplay::BorderCorner>;

    // The place for a corner so that its sides run straight along X or Z, if one of the corners beside it is nearly in one row
    // with it. The reach is in meters.
    [[nodiscard]] glm::vec2 AlignCorner(std::span<const Gameplay::BorderCorner> border, std::size_t corner, glm::vec2 place,
                                        float reach);

    [[nodiscard]] Border MoveCorner(std::span<const Gameplay::BorderCorner> border, std::size_t corner, glm::vec2 place);

    // The side stays parallel to itself: only the part of the shift across it counts.
    [[nodiscard]] Border MoveSide(std::span<const Gameplay::BorderCorner> border, std::size_t side, glm::vec2 shift);

    // The new corner comes behind the one where the side begins, as near to the place as the side allows. Both new sides have
    // a tape if the old one had it.
    [[nodiscard]] Border AddCorner(std::span<const Gameplay::BorderCorner> border, std::size_t side, glm::vec2 place);

    [[nodiscard]] Border RemoveCorner(std::span<const Gameplay::BorderCorner> border, std::size_t corner);

    // The point of the side that is the nearest to the place.
    [[nodiscard]] glm::vec2 FindPointOnSide(std::span<const Gameplay::BorderCorner> border, std::size_t side, glm::vec2 place);
}
