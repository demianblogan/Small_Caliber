#pragma once

#include "Gameplay/GroundShapes.h"
#include "Gameplay/Props.h"
#include "World/GroundMap.h"

#include <glm/vec2.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // What a thing means for a tank that wants to drive there.
    enum class Hindrance
    {
        Closed,    // Stops it
        SmallTree, // Falls, but takes a part of the speed
        Light,     // Is crushed: fences, crates, tents
        Bush,      // Hardly matters
        Wreck,     // Can be pushed away, but slowly
    };

    // Where the middle of a tank can be, and how gladly it drives there: the level in small squares. The game looks for ways
    // on it, and the check of a level uses the same one.
    //
    // Things can be taken away and put back at any time.
    class DrivingMap
    {
    public:
        static constexpr float CellSize = 0.5f; // In meters
        static constexpr float Reach = 1.35f;   // Half the width of a tank and a little room at its sides

        // Everything outside of the border and in deep water is closed, see World::GroundMap::CreateDeepWaterOutlines().
        DrivingMap(Outline border, std::span<const std::vector<glm::vec2>> deepWater);

        // Tanks cross brooks and fords, but prefer dry ground.
        void AddShallowWater(const World::GroundMap& ground);

        // The shape lies in the world. Only what was added may be removed.
        void Add(Hindrance hindrance, const FootprintPart& shape);
        void Remove(Hindrance hindrance, const FootprintPart& shape);

        [[nodiscard]] glm::ivec2 GetCellCount() const noexcept;

        [[nodiscard]] bool IsOnMap(glm::ivec2 cell) const noexcept
        {
            return cell.x >= 0 && cell.y >= 0 && cell.x < m_count.x && cell.y < m_count.y;
        }

        // The cell may lie outside of the map.
        [[nodiscard]] glm::ivec2 FindCell(glm::vec2 place) const;

        // The middle of the cell.
        [[nodiscard]] glm::vec2 GetPlace(glm::ivec2 cell) const;

        // Another number after every change by Add() or Remove().
        [[nodiscard]] std::uint32_t GetVersion() const noexcept;

        // Of a cell on the map.
        [[nodiscard]] bool IsClosed(glm::ivec2 cell) const
        {
            return m_costs[GetIndex(cell)] == ClosedCost;
        }

        [[nodiscard]] bool IsBlockedBy(Hindrance hindrance, glm::ivec2 cell) const;
        [[nodiscard]] bool IsNarrow(glm::ivec2 cell) const; // Open, but right beside something closed
        [[nodiscard]] bool IsWet(glm::ivec2 cell) const;

        // How long a meter here seems to a tank: 1 on open ground, more where it would rather not drive. The cell must be
        // open.
        [[nodiscard]] float GetCost(glm::ivec2 cell) const
        {
            return m_costs[GetIndex(cell)];
        }

    private:
        static constexpr std::size_t HindranceCount = 5;

        struct Cell
        {
            std::array<std::uint8_t, HindranceCount> things{}; // How many of each kind are in the way
            std::uint8_t closedNeighbors = 0;                  // How many closed things make it narrow

            // By what never changes.
            bool isAlwaysClosed = false;
            bool isAlwaysNarrow = false;
            bool isWet = false;
        };

        static constexpr float ClosedCost = 0.0f;

        [[nodiscard]] static float CalculateCost(const Cell& cell);

        [[nodiscard]] std::size_t GetIndex(glm::ivec2 cell) const
        {
            return static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(m_count.x) + static_cast<std::size_t>(cell.x);
        }

        [[nodiscard]] auto& Get(this auto& self, glm::ivec2 cell)
        {
            return self.m_cells[self.GetIndex(cell)];
        }

        // Calls the function for all cells of a rectangle that are on the map, and calculates their costs again.
        template <typename Visit>
        void VisitCells(glm::vec2 lowest, glm::vec2 highest, const Visit& visit);

        // Closes one side of an outline, and what is too near to it.
        void CloseSide(Outline outline, bool isInsideClosed);

        void Change(Hindrance hindrance, const FootprintPart& shape, int difference);

        glm::vec2 m_lowest{0.0f};
        glm::ivec2 m_count{0};
        std::vector<Cell> m_cells;

        // What follows from the cells. A search asks for it up to a million times, so it has to be ready.
        std::vector<float> m_costs;
        std::uint32_t m_version = 0;
    };
}
