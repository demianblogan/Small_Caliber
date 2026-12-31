#include "Gameplay/LevelCheck.h"

#include "Gameplay/Groves.h"
#include "Gameplay/LevelBuilding.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Props.h"
#include "World/GroundMap.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <string_view>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Something that stops a tank: round or a rectangle.
        struct Obstacle
        {
            std::string_view name;
            FootprintPart shape;       // In the world
            bool canBeCleared = false; // A tank fells it or shoots it to pieces
        };

        // A closed line through the points.
        using Outline = std::span<const glm::vec2>;

        float CalculateDistance(glm::vec2 place, const FootprintPart& shape)
        {
            const glm::vec2 way = place - shape.middle;
            if (shape.radius > 0.0f)
                return std::max(glm::length(way) - shape.radius, 0.0f);

            // Counter-clockwise from above, and Z grows downwards.
            const glm::vec2 right(std::cos(shape.heading), -std::sin(shape.heading));
            const glm::vec2 down(-right.y, right.x);
            const glm::vec2 turned(glm::dot(way, right), glm::dot(way, down));

            return glm::length(glm::max(glm::abs(turned) - shape.size * 0.5f, glm::vec2(0.0f)));
        }

        float CalculateDistance(glm::vec2 place, glm::vec2 start, glm::vec2 end)
        {
            const glm::vec2 side = end - start;
            const float length = glm::dot(side, side);
            const float way = length > 0.0f ? std::clamp(glm::dot(place - start, side) / length, 0.0f, 1.0f) : 0.0f;

            return glm::distance(place, start + side * way);
        }

        float CalculateDistanceToLine(glm::vec2 place, Outline outline)
        {
            float shortest = 2.0f * MaxLevelReach;
            for (std::size_t index = 0; index < outline.size(); ++index)
                shortest = std::min(shortest, CalculateDistance(place, outline[index], outline[(index + 1) % outline.size()]));

            return shortest;
        }

        // Counts how often a line to the right crosses the outline.
        bool IsInside(glm::vec2 place, Outline outline)
        {
            bool isInside = false;
            for (std::size_t index = 0; index < outline.size(); ++index)
            {
                const glm::vec2 start = outline[index];
                const glm::vec2 end = outline[(index + 1) % outline.size()];
                if ((start.y > place.y) != (end.y > place.y) &&
                    place.x < start.x + (end.x - start.x) * (place.y - start.y) / (end.y - start.y))
                    isInside = !isInside;
            }

            return isInside;
        }

        // Everything of a level that the check needs.
        struct Surroundings
        {
            std::vector<glm::vec2> border;
            std::vector<PlantPlace> plants;
            std::vector<PropPlace> props;
            World::GroundMap ground;
            std::vector<std::vector<glm::vec2>> deepWater;
            std::vector<Obstacle> obstacles;
        };

        Surroundings CollectSurroundings(const Level& level)
        {
            std::vector<PropPlace> props = CollectProps(level);
            World::GroundMap ground = CreateGroundMap(level, props);
            const GroveContents groves = GrowGroves(level, props, ground);
            props.append_range(groves.props);

            Surroundings surroundings{.plants = level.plants, .props = std::move(props), .ground = std::move(ground)};
            surroundings.plants.append_range(groves.plants);
            surroundings.deepWater = surroundings.ground.CreateDeepWaterOutlines();
            for (const BorderCorner& corner : level.border)
                surroundings.border.push_back(corner.place);

            for (const PlantPlace& plant : surroundings.plants)
                if (const PlantTraits& traits = GetPlantTraits(plant.kind); traits.size != PlantSize::Bush)
                    surroundings.obstacles.push_back(Obstacle{
                        .name = PlantNames[std::to_underlying(plant.kind)],
                        .shape = {.middle = glm::vec2(plant.x, plant.z), .radius = traits.trunkRadius * plant.scale},
                        .canBeCleared = traits.size == PlantSize::SmallTree,
                    });
            for (const PropPlace& prop : surroundings.props)
                for (const FootprintPart& part : PlaceFootprint(prop))
                    surroundings.obstacles.push_back(Obstacle{.name = PropNames[std::to_underlying(prop.kind)],
                                                              .shape = part,
                                                              .canBeCleared = IsBarrier(prop.kind)});
            for (const Block& block : level.blocks)
                surroundings.obstacles.push_back(Obstacle{.name = "Block",
                                                          .shape = {.middle = glm::vec2(block.x, block.z),
                                                                    .size = glm::vec2(block.size.x, block.size.z),
                                                                    .heading = glm::radians(block.headingInDegrees)}});

            return surroundings;
        }

        // Where the middle of a tank can be: the level in small squares.
        class DrivingMap
        {
        public:
            explicit DrivingMap(const Surroundings& surroundings)
            {
                glm::vec2 highest = surroundings.border.front();
                m_lowest = highest;
                for (const glm::vec2 corner : surroundings.border)
                {
                    m_lowest = glm::min(m_lowest, corner);
                    highest = glm::max(highest, corner);
                }
                m_count = glm::ivec2(glm::ceil((highest - m_lowest) / CellSize));
                m_cells.resize(static_cast<std::size_t>(m_count.x) * static_cast<std::size_t>(m_count.y), Cell::Free);

                for (int row = 0; row < m_count.y; ++row)
                    for (int column = 0; column < m_count.x; ++column)
                    {
                        const glm::ivec2 cell(column, row);
                        if (const glm::vec2 place = GetPlace(cell);
                            !IsInside(place, surroundings.border) ||
                            CalculateDistanceToLine(place, surroundings.border) < Reach)
                            Get(cell) = Cell::Closed;
                    }
                for (const std::vector<glm::vec2>& water : surroundings.deepWater)
                    CloseWater(water);
                for (const Obstacle& obstacle : surroundings.obstacles)
                    if (!obstacle.canBeCleared)
                        CloseObstacle(obstacle.shape);
            }

            // Marks everything that a tank reaches from the place.
            void DriveFrom(glm::vec2 place)
            {
                std::vector<glm::ivec2> open;
                const auto visit = [&](glm::ivec2 cell)
                {
                    if (IsOnMap(cell) && Get(cell) == Cell::Free)
                    {
                        Get(cell) = Cell::Reached;
                        open.push_back(cell);
                    }
                };

                visit(FindCell(place));
                while (!open.empty())
                {
                    const glm::ivec2 cell = open.back();
                    open.pop_back();
                    for (const glm::ivec2 step : {glm::ivec2(1, 0), glm::ivec2(-1, 0), glm::ivec2(0, 1), glm::ivec2(0, -1)})
                        visit(cell + step);
                }
            }

            [[nodiscard]] bool IsReached(glm::vec2 place, float tolerance) const
            {
                const auto cells = static_cast<int>(std::ceil(tolerance / CellSize));
                for (int row = -cells; row <= cells; ++row)
                    for (int column = -cells; column <= cells; ++column)
                    {
                        const glm::ivec2 cell = FindCell(place) + glm::ivec2(column, row);
                        if (IsOnMap(cell) && Get(cell) == Cell::Reached && glm::distance(GetPlace(cell), place) <= tolerance)
                            return true;
                    }

                return false;
            }

            static constexpr float CellSize = 0.5f; // In meters
            static constexpr float Reach = 1.35f;   // Half the width of a tank and a little room at its sides

        private:
            enum class Cell : std::uint8_t
            {
                Free,
                Closed,
                Reached,
            };

            [[nodiscard]] glm::ivec2 FindCell(glm::vec2 place) const
            {
                return glm::ivec2(glm::floor((place - m_lowest) / CellSize));
            }

            [[nodiscard]] glm::vec2 GetPlace(glm::ivec2 cell) const
            {
                return m_lowest + (glm::vec2(cell) + 0.5f) * CellSize;
            }

            [[nodiscard]] bool IsOnMap(glm::ivec2 cell) const
            {
                return cell.x >= 0 && cell.y >= 0 && cell.x < m_count.x && cell.y < m_count.y;
            }

            [[nodiscard]] auto& Get(this auto& self, glm::ivec2 cell)
            {
                return self.m_cells[static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(self.m_count.x) +
                                    static_cast<std::size_t>(cell.x)];
            }

            template <typename IsClosed>
            void CloseCells(glm::vec2 lowest, glm::vec2 highest, const IsClosed& isClosed)
            {
                const glm::ivec2 first = glm::max(FindCell(lowest), glm::ivec2(0));
                const glm::ivec2 last = glm::min(FindCell(highest), m_count - 1);
                for (int row = first.y; row <= last.y; ++row)
                    for (int column = first.x; column <= last.x; ++column)
                        if (const glm::ivec2 cell(column, row); Get(cell) == Cell::Free && isClosed(GetPlace(cell)))
                            Get(cell) = Cell::Closed;
            }

            void CloseWater(Outline water)
            {
                glm::vec2 lowest = water.front();
                glm::vec2 highest = water.front();
                for (const glm::vec2 point : water)
                {
                    lowest = glm::min(lowest, point);
                    highest = glm::max(highest, point);
                }
                CloseCells(lowest - Reach, highest + Reach, [water](glm::vec2 place)
                           { return IsInside(place, water) || CalculateDistanceToLine(place, water) < Reach; });
            }

            void CloseObstacle(const FootprintPart& shape)
            {
                const float radius = std::max(shape.radius, glm::length(shape.size) * 0.5f) + Reach;
                CloseCells(shape.middle - radius, shape.middle + radius,
                           [&shape](glm::vec2 place) { return CalculateDistance(place, shape) < Reach; });
            }

            glm::vec2 m_lowest{0.0f};
            glm::ivec2 m_count{0};
            std::vector<Cell> m_cells;
        };

        // A place where a tank starts.
        struct Start
        {
            std::string name;
            glm::vec2 place{0.0f};
        };

        std::string Format(glm::vec2 place)
        {
            return std::format("[{:.4g}, {:.4g}]", place.x, place.y);
        }

        // Returns true if nothing is in the way of the tank. It may turn at once, so its corners need room, too.
        bool CheckStart(const Start& start, const Surroundings& surroundings, std::vector<LevelProblem>& problems)
        {
            constexpr float CornerReach = 2.5f; // In meters, from the middle of a tank

            const std::size_t earlierCount = problems.size();
            if (!IsInside(start.place, surroundings.border))
                problems.push_back(LevelProblem{std::format("{} starts outside of the border", start.name), start.place});
            else if (CalculateDistanceToLine(start.place, surroundings.border) < CornerReach)
                problems.push_back(LevelProblem{std::format("{} starts too near to the border", start.name), start.place});

            if (std::ranges::any_of(
                    surroundings.deepWater, [&start](const std::vector<glm::vec2>& water)
                    { return IsInside(start.place, water) || CalculateDistanceToLine(start.place, water) < CornerReach; }))
                problems.push_back(LevelProblem{std::format("{} starts in deep water", start.name), start.place});

            for (const Obstacle& obstacle : surroundings.obstacles)
                if (CalculateDistance(start.place, obstacle.shape) < CornerReach)
                    problems.push_back(LevelProblem{std::format("{} starts too near to the {} at {}", start.name,
                                                                obstacle.name, Format(obstacle.shape.middle)),
                                                    start.place});

            return problems.size() == earlierCount;
        }

        void CheckWater(const Surroundings& surroundings, std::vector<LevelProblem>& problems)
        {
            constexpr float WetDepth = 0.05f; // In meters

            const auto check = [&](std::string_view name, glm::vec2 place)
            {
                if (surroundings.ground.ReadWaterDepth(place) > WetDepth)
                    problems.push_back(
                        LevelProblem{std::format("The {} at {} stands in the water", name, Format(place)), place});
            };
            for (const PlantPlace& plant : surroundings.plants)
                check(PlantNames[std::to_underlying(plant.kind)], glm::vec2(plant.x, plant.z));
            for (const PropPlace& prop : surroundings.props)
                if (prop.kind != PropKind::Boulder && prop.kind != PropKind::FlatBoulder &&
                    prop.kind != PropKind::WoodenBridge && prop.kind != PropKind::Reeds)
                    check(PropNames[std::to_underlying(prop.kind)], glm::vec2(prop.x, prop.z));
        }

        // One message for every side is enough.
        void CheckOpenSides(const Level& level, const DrivingMap& map, std::vector<LevelProblem>& problems)
        {
            for (std::size_t index = 0; index < level.border.size(); ++index)
            {
                if (level.border[index].hasTape)
                    continue;

                const glm::vec2 start = level.border[index].place;
                const glm::vec2 end = level.border[(index + 1) % level.border.size()].place;
                const float length = glm::distance(start, end);

                // At a corner the tape of the next side is seen.
                for (float way = DrivingMap::Reach; way < length - DrivingMap::Reach; way += DrivingMap::CellSize)
                    if (const glm::vec2 place = start + (end - start) * (way / length);
                        map.IsReached(place, DrivingMap::Reach + DrivingMap::CellSize))
                    {
                        problems.push_back(
                            LevelProblem{std::format("The side of the border from {} to {} has no tape, but nothing closes "
                                                     "the way to it at {}",
                                                     Format(start), Format(end), Format(place)),
                                         place});
                        break;
                    }
            }
        }
    }

    std::vector<LevelProblem> CheckLevel(const Level& level)
    {
        constexpr float TankLength = 5.0f; // In meters, with a little room

        const Surroundings surroundings = CollectSurroundings(level);
        std::vector<Start> starts{Start{"The player", level.playerPlace}};
        for (const EnemyPlace& enemy : level.enemies)
            starts.push_back(Start{std::format("The enemy at {}", Format(enemy.place)), enemy.place});

        std::vector<LevelProblem> problems;
        std::vector<bool> areFree;
        for (std::size_t index = 0; index < starts.size(); ++index)
        {
            areFree.push_back(CheckStart(starts[index], surroundings, problems));
            for (std::size_t other = 0; other < index; ++other)
                if (glm::distance(starts[index].place, starts[other].place) < TankLength)
                    problems.push_back(LevelProblem{std::format("{} starts too near to another tank", starts[index].name),
                                                    starts[index].place});
        }

        CheckWater(surroundings, problems);

        // Without a free start everything else would be reported, too.
        if (!areFree.front())
            return problems;

        DrivingMap map(surroundings);
        map.DriveFrom(level.playerPlace);
        for (std::size_t index = 1; index < starts.size(); ++index)
            if (areFree[index] && !map.IsReached(starts[index].place, DrivingMap::CellSize))
                problems.push_back(
                    LevelProblem{std::format("{} cannot be reached by the player", starts[index].name), starts[index].place});
        CheckOpenSides(level, map, problems);

        return problems;
    }
}
