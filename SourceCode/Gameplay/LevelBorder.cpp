#include "Gameplay/LevelBorder.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Positive if the third point lies on one side of the line through the first two, negative on the other side.
        float CalculateSide(glm::vec2 from, glm::vec2 to, glm::vec2 point)
        {
            return (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x);
        }

        bool AreOnDifferentSides(float first, float second)
        {
            return (first <= 0.0f && second >= 0.0f) || (first >= 0.0f && second <= 0.0f);
        }

        // Also true if one line only touches the other.
        bool AreCrossing(glm::vec2 firstFrom, glm::vec2 firstTo, glm::vec2 secondFrom, glm::vec2 secondTo)
        {
            // Lines in one row are on no side of each other, but may still lie apart.
            const auto areApart = [](float a, float b, float c, float d)
            { return std::max(a, b) < std::min(c, d) || std::max(c, d) < std::min(a, b); };
            if (areApart(firstFrom.x, firstTo.x, secondFrom.x, secondTo.x) ||
                areApart(firstFrom.y, firstTo.y, secondFrom.y, secondTo.y))
                return false;

            return AreOnDifferentSides(CalculateSide(firstFrom, firstTo, secondFrom),
                                       CalculateSide(firstFrom, firstTo, secondTo)) &&
                   AreOnDifferentSides(CalculateSide(secondFrom, secondTo, firstFrom),
                                       CalculateSide(secondFrom, secondTo, firstTo));
        }

        // True if a side meets another one that is not its neighbor.
        bool IsCrossingItself(std::span<const BorderCorner> border)
        {
            const std::size_t count = border.size();
            for (std::size_t first = 0; first < count; ++first)
                for (std::size_t second = first + 2; second < count; ++second)
                {
                    const bool areNeighbors = (second + 1) % count == first;
                    if (!areNeighbors && AreCrossing(border[first].place, border[first + 1].place, border[second].place,
                                                     border[(second + 1) % count].place))
                        return true;
                }

            return false;
        }

        // Something in the border where neither a tank nor the tape would fit, or nothing.
        std::optional<std::string> FindBadCorner(std::span<const BorderCorner> border)
        {
            constexpr float MinSideLength = 3.0f;
            constexpr float MinAngleInDegrees = 45.0f;

            for (std::size_t index = 0; index < border.size(); ++index)
            {
                const glm::vec2 place = border[index].place;
                const glm::vec2 previous = border[(index + border.size() - 1) % border.size()].place - place;
                const glm::vec2 next = border[(index + 1) % border.size()].place - place;
                if (glm::length(next) < MinSideLength)
                    return std::format("the side of the border behind [{}, {}] is shorter than {} m", place.x, place.y,
                                       MinSideLength);

                // With a little tolerance for an angle of exactly 45 degrees.
                const float cosine = glm::dot(glm::normalize(previous), glm::normalize(next));
                if (cosine > std::cos(glm::radians(MinAngleInDegrees)) + 0.001f)
                    return std::format("the corner of the border at [{}, {}] is sharper than {} degrees", place.x, place.y,
                                       MinAngleInDegrees);
            }

            return std::nullopt;
        }
    }

    std::optional<std::string> FindBorderMistake(std::span<const BorderCorner> border)
    {
        if (border.size() < MinCornerCount)
            return "the border needs at least three corners";
        if (border.front().place == border.back().place)
            return "the last corner of the border is connected with the first one, do not repeat it";
        if (IsCrossingItself(border))
            return "the border crosses itself";

        return FindBadCorner(border);
    }
}
