#include "Gameplay/DrivingMap.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <limits>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // So near to something closed a tank would hit it with its corners while it turns.
        constexpr float NarrowReach = DrivingMap::Reach + 0.9f; // In meters
    }

    DrivingMap::DrivingMap(Outline border, std::span<const std::vector<glm::vec2>> deepWater)
    {
        assert(!border.empty());

        glm::vec2 highest = border.front();
        m_lowest = highest;
        for (const glm::vec2 corner : border)
        {
            m_lowest = glm::min(m_lowest, corner);
            highest = glm::max(highest, corner);
        }
        m_count = glm::ivec2(glm::ceil((highest - m_lowest) / CellSize));
        m_cells.resize(static_cast<std::size_t>(m_count.x) * static_cast<std::size_t>(m_count.y));
        m_costs.resize(m_cells.size(), CalculateCost(Cell{}));

        CloseSide(border, false);
        for (const std::vector<glm::vec2>& water : deepWater)
            CloseSide(water, true);
    }

    void DrivingMap::AddShallowWater(const World::GroundMap& ground)
    {
        constexpr float WetDepth = 0.1f; // In meters

        for (int row = 0; row < m_count.y; ++row)
            for (int column = 0; column < m_count.x; ++column)
            {
                const glm::ivec2 cell(column, row);
                Get(cell).isWet = ground.ReadWaterDepth(GetPlace(cell)) > WetDepth;
                m_costs[GetIndex(cell)] = CalculateCost(Get(cell));
            }
    }

    void DrivingMap::Add(Hindrance hindrance, const FootprintPart& shape)
    {
        Change(hindrance, shape, 1);
    }

    void DrivingMap::Remove(Hindrance hindrance, const FootprintPart& shape)
    {
        Change(hindrance, shape, -1);
    }

    glm::ivec2 DrivingMap::GetCellCount() const noexcept
    {
        return m_count;
    }

    glm::ivec2 DrivingMap::FindCell(glm::vec2 place) const
    {
        return glm::ivec2(glm::floor((place - m_lowest) / CellSize));
    }

    glm::vec2 DrivingMap::GetPlace(glm::ivec2 cell) const
    {
        return m_lowest + (glm::vec2(cell) + 0.5f) * CellSize;
    }

    std::uint32_t DrivingMap::GetVersion() const noexcept
    {
        return m_version;
    }

    bool DrivingMap::IsBlockedBy(Hindrance hindrance, glm::ivec2 cell) const
    {
        return Get(cell).things[std::to_underlying(hindrance)] > 0;
    }

    bool DrivingMap::IsNarrow(glm::ivec2 cell) const
    {
        return !IsClosed(cell) && (Get(cell).isAlwaysNarrow || Get(cell).closedNeighbors > 0);
    }

    bool DrivingMap::IsWet(glm::ivec2 cell) const
    {
        return Get(cell).isWet;
    }

    float DrivingMap::CalculateCost(const Cell& cell)
    {
        const auto isBlockedBy = [&cell](Hindrance hindrance) { return cell.things[std::to_underlying(hindrance)] > 0; };
        if (cell.isAlwaysClosed || isBlockedBy(Hindrance::Closed))
            return ClosedCost;

        // A tank is about 2.7 m wide here, so crushing a fence costs as much as a detour of 11 m, felling a tree one of 24 m.
        float cost = 1.0f;
        if (cell.isAlwaysNarrow || cell.closedNeighbors > 0)
            cost += 0.6f;
        if (cell.isWet)
            cost += 1.0f;
        if (isBlockedBy(Hindrance::SmallTree))
            cost += 9.0f;
        if (isBlockedBy(Hindrance::Light))
            cost += 4.0f;
        if (isBlockedBy(Hindrance::Bush))
            cost += 0.5f;
        if (isBlockedBy(Hindrance::Wreck))
            cost += 11.0f; // Only if there is hardly another way

        return cost;
    }

    template <typename Visit>
    void DrivingMap::VisitCells(glm::vec2 lowest, glm::vec2 highest, const Visit& visit)
    {
        const glm::ivec2 first = glm::max(FindCell(lowest), glm::ivec2(0));
        const glm::ivec2 last = glm::min(FindCell(highest), m_count - 1);
        for (int row = first.y; row <= last.y; ++row)
            for (int column = first.x; column <= last.x; ++column)
            {
                const glm::ivec2 cell(column, row);
                visit(Get(cell), GetPlace(cell));
                m_costs[GetIndex(cell)] = CalculateCost(Get(cell));
            }
    }

    void DrivingMap::CloseSide(Outline outline, bool isInsideClosed)
    {
        // Row by row and side by side: a river has thousands of points, and asking every cell about all of them takes seconds.
        std::vector<float> crossings;
        for (int row = 0; row < m_count.y; ++row)
        {
            const float z = GetPlace(glm::ivec2(0, row)).y;
            crossings.clear();
            for (std::size_t index = 0; index < outline.size(); ++index)
            {
                const glm::vec2 start = outline[index];
                const glm::vec2 end = outline[(index + 1) % outline.size()];
                if ((start.y > z) != (end.y > z))
                    crossings.push_back(start.x + (end.x - start.x) * (z - start.y) / (end.y - start.y));
            }
            std::ranges::sort(crossings);

            // Between an odd crossing and the next one is the inside.
            std::size_t passed = 0;
            for (int column = 0; column < m_count.x; ++column)
            {
                const glm::ivec2 cell(column, row);
                while (passed < crossings.size() && crossings[passed] < GetPlace(cell).x)
                    ++passed;
                if ((passed % 2 == 1) == isInsideClosed)
                {
                    Get(cell).isAlwaysClosed = true;
                    m_costs[GetIndex(cell)] = ClosedCost;
                }
            }
        }

        for (std::size_t index = 0; index < outline.size(); ++index)
        {
            const glm::vec2 start = outline[index];
            const glm::vec2 end = outline[(index + 1) % outline.size()];
            VisitCells(glm::min(start, end) - NarrowReach, glm::max(start, end) + NarrowReach,
                       [&](Cell& cell, glm::vec2 place)
                       {
                           const float distance = CalculateDistance(place, start, end);
                           cell.isAlwaysClosed = cell.isAlwaysClosed || distance < Reach;
                           cell.isAlwaysNarrow = cell.isAlwaysNarrow || distance < NarrowReach;
                       });
        }
    }

    void DrivingMap::Change(Hindrance hindrance, const FootprintPart& shape, int difference)
    {
        const auto change = [difference](std::uint8_t& count)
        {
            assert(difference > 0 ? count < std::numeric_limits<std::uint8_t>::max() : count > 0);
            count = static_cast<std::uint8_t>(count + difference);
        };

        ++m_version;
        const bool isClosing = hindrance == Hindrance::Closed;
        const float reach = isClosing ? NarrowReach : Reach;
        const float radius = std::max(shape.radius, glm::length(shape.size) * 0.5f) + reach;
        VisitCells(shape.middle - radius, shape.middle + radius,
                   [&](Cell& cell, glm::vec2 place)
                   {
                       const float distance = CalculateDistance(place, shape);
                       if (distance < Reach)
                           change(cell.things[std::to_underlying(hindrance)]);
                       if (isClosing && distance < NarrowReach)
                           change(cell.closedNeighbors);
                   });
    }
}
