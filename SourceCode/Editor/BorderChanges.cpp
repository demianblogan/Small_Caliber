#include "Editor/BorderChanges.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <iterator>

namespace SmallCaliber::Editor
{
    using Gameplay::BorderCorner;

    namespace
    {
        // To a centimeter, and not out of the largest level.
        glm::vec2 RoundPlace(glm::vec2 place)
        {
            constexpr float StepsPerMeter = 100.0f;

            return glm::clamp(glm::round(place * StepsPerMeter) / StepsPerMeter, -Gameplay::MaxLevelReach,
                              Gameplay::MaxLevelReach);
        }
    }

    glm::vec2 AlignCorner(std::span<const BorderCorner> border, std::size_t corner, glm::vec2 place, float reach)
    {
        assert(corner < border.size());

        const glm::vec2 previous = border[(corner + border.size() - 1) % border.size()].place;
        const glm::vec2 next = border[(corner + 1) % border.size()].place;
        const auto align = [reach](float value, float first, float second)
        {
            const float nearest = std::abs(first - value) <= std::abs(second - value) ? first : second;

            return std::abs(nearest - value) <= reach ? nearest : value;
        };

        return glm::vec2(align(place.x, previous.x, next.x), align(place.y, previous.y, next.y));
    }

    Border MoveCorner(std::span<const BorderCorner> border, std::size_t corner, glm::vec2 place)
    {
        Border changed(border.begin(), border.end());
        changed.at(corner).place = RoundPlace(place);

        return changed;
    }

    Border MoveSide(std::span<const BorderCorner> border, std::size_t side, glm::vec2 shift)
    {
        Border changed(border.begin(), border.end());
        BorderCorner& start = changed.at(side);
        BorderCorner& end = changed[(side + 1) % changed.size()];
        const glm::vec2 along = glm::normalize(end.place - start.place);
        const glm::vec2 across(-along.y, along.x);
        const glm::vec2 way = across * glm::dot(shift, across);
        start.place = RoundPlace(start.place + way);
        end.place = RoundPlace(end.place + way);

        return changed;
    }

    Border AddCorner(std::span<const BorderCorner> border, std::size_t side, glm::vec2 place)
    {
        const BorderCorner corner{.place = RoundPlace(FindPointOnSide(border, side, place)), .hasTape = border[side].hasTape};
        Border changed(border.begin(), border.end());
        changed.insert(changed.begin() + static_cast<std::ptrdiff_t>(side) + 1, corner);

        return changed;
    }

    Border RemoveCorner(std::span<const BorderCorner> border, std::size_t corner)
    {
        assert(corner < border.size());

        Border changed(border.begin(), border.end());
        changed.erase(changed.begin() + static_cast<std::ptrdiff_t>(corner));

        return changed;
    }

    glm::vec2 FindPointOnSide(std::span<const BorderCorner> border, std::size_t side, glm::vec2 place)
    {
        assert(side < border.size());

        const glm::vec2 start = border[side].place;
        const glm::vec2 way = border[(side + 1) % border.size()].place - start;

        return start + way * std::clamp(glm::dot(place - start, way) / std::max(glm::dot(way, way), 0.001f), 0.0f, 1.0f);
    }
}
