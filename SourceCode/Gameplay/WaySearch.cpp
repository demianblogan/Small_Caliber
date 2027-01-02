#include "Gameplay/WaySearch.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <numbers>
#include <optional>
#include <queue>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float Unknown = std::numeric_limits<float>::max();

        // A tank that is pressed to a wall stands on a closed cell.
        std::optional<glm::ivec2> FindOpenCell(const DrivingMap& map, glm::vec2 place)
        {
            constexpr float MaxDistance = 4.0f; // In meters
            constexpr int CellReach = static_cast<int>(MaxDistance / DrivingMap::CellSize);

            const glm::ivec2 middle = map.FindCell(place);
            if (map.IsOnMap(middle) && !map.IsClosed(middle))
                return middle;

            std::optional<glm::ivec2> nearest;
            float shortest = MaxDistance;
            for (int row = -CellReach; row <= CellReach; ++row)
                for (int column = -CellReach; column <= CellReach; ++column)
                {
                    const glm::ivec2 cell = middle + glm::ivec2(column, row);
                    if (!map.IsOnMap(cell) || map.IsClosed(cell))
                        continue;
                    if (const float distance = glm::distance(map.GetPlace(cell), place); distance < shortest)
                    {
                        shortest = distance;
                        nearest = cell;
                    }
                }

            return nearest;
        }

        // The shortest way in steps to the eight neighbors if nothing is in between. In meters.
        float EstimateWay(glm::ivec2 from, glm::ivec2 to)
        {
            const glm::ivec2 way = glm::abs(to - from);
            const auto longer = static_cast<float>(std::max(way.x, way.y));
            const auto shorter = static_cast<float>(std::min(way.x, way.y));

            return (longer + shorter * (std::numbers::sqrt2_v<float> - 1.0f)) * DrivingMap::CellSize;
        }

        struct CellWay
        {
            std::vector<glm::ivec2> cells;
            std::vector<float> costs; // From the start to each of them
            bool isComplete = false;
        };

        // The algorithm A*: the cells that promise the shortest way are examined first.
        CellWay SearchCells(const DrivingMap& map, glm::ivec2 start, glm::ivec2 goal, float longestCost)
        {
            struct Candidate
            {
                float estimate = 0.0f; // Of the whole way through this cell
                float cost = 0.0f;     // Up to it
                glm::ivec2 cell{0};

                bool operator>(const Candidate& other) const
                {
                    return estimate > other.estimate;
                }
            };

            constexpr std::array Steps{glm::ivec2(1, 0), glm::ivec2(-1, 0), glm::ivec2(0, 1),  glm::ivec2(0, -1),
                                       glm::ivec2(1, 1), glm::ivec2(1, -1), glm::ivec2(-1, 1), glm::ivec2(-1, -1)};

            const glm::ivec2 count = map.GetCellCount();
            const auto getIndex = [&count](glm::ivec2 cell)
            {
                return static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(count.x) + static_cast<std::size_t>(cell.x);
            };
            const std::size_t cellCount = static_cast<std::size_t>(count.x) * static_cast<std::size_t>(count.y);
            std::vector<float> costs(cellCount, Unknown);
            std::vector<glm::ivec2> previous(cellCount);

            std::priority_queue<Candidate, std::vector<Candidate>, std::greater<>> open;
            costs[getIndex(start)] = 0.0f;
            open.push(Candidate{.estimate = EstimateWay(start, goal), .cell = start});
            glm::ivec2 nearest = start;
            float shortestRest = EstimateWay(start, goal);
            while (!open.empty() && nearest != goal)
            {
                const Candidate current = open.top();
                open.pop();
                if (current.estimate > longestCost)
                    break;
                if (current.cost > costs[getIndex(current.cell)])
                    continue; // A shorter way there was found later
                const float currentCost = map.GetCost(current.cell);

                if (const float rest = EstimateWay(current.cell, goal); rest < shortestRest)
                {
                    shortestRest = rest;
                    nearest = current.cell;
                }

                for (const glm::ivec2 step : Steps)
                {
                    const glm::ivec2 next = current.cell + step;
                    if (!map.IsOnMap(next) || map.IsClosed(next))
                        continue;

                    // Not between two corners that touch each other.
                    const bool isDiagonal = step.x != 0 && step.y != 0;
                    if (isDiagonal &&
                        (map.IsClosed(glm::ivec2(next.x, current.cell.y)) || map.IsClosed(glm::ivec2(current.cell.x, next.y))))
                        continue;

                    const float length = DrivingMap::CellSize * (isDiagonal ? std::numbers::sqrt2_v<float> : 1.0f);
                    const float cost = current.cost + length * (currentCost + map.GetCost(next)) * 0.5f;
                    const std::size_t nextIndex = getIndex(next);
                    if (cost < costs[nextIndex])
                    {
                        costs[nextIndex] = cost;
                        previous[nextIndex] = current.cell;
                        open.push(Candidate{.estimate = cost + EstimateWay(next, goal), .cost = cost, .cell = next});
                    }
                }
            }

            CellWay way{.cells = {nearest}, .costs = {costs[getIndex(nearest)]}, .isComplete = nearest == goal};
            while (way.cells.back() != start)
            {
                way.cells.push_back(previous[getIndex(way.cells.back())]);
                way.costs.push_back(costs[getIndex(way.cells.back())]);
            }
            std::ranges::reverse(way.cells);
            std::ranges::reverse(way.costs);

            return way;
        }

        // The way over the cells turns only by 45 degrees and looks like stairs. Straight lines replace as much of it as they
        // can without becoming worse: through a fence that the way goes around, for example. There is a place
        // for every cell.
        std::vector<glm::vec2> Straighten(const DrivingMap& map, const CellWay& way, const std::vector<glm::vec2>& places)
        {
            // A line touches a few more cells of a fence or a narrow place than the stairs do.
            constexpr float Tolerance = 0.5f; // In meters

            std::vector<glm::vec2> points{places.front()};
            std::size_t start = 0;
            while (start + 1 < places.size())
            {
                std::size_t end = start + 1;
                while (end + 1 < places.size() && CalculateLineCost(map, places[start], places[end + 1]) <=
                                                      way.costs[end + 1] - way.costs[start] + Tolerance)
                    ++end;
                points.push_back(places[end]);
                start = end;
            }

            return points;
        }
    }

    Way FindWay(const DrivingMap& map, glm::vec2 start, glm::vec2 goal, float longestCost)
    {
        const std::optional<glm::ivec2> startCell = FindOpenCell(map, start);
        if (!startCell.has_value())
            return {};

        // Without an open place at the goal the search ends as near to it as possible.
        const std::optional<glm::ivec2> openGoal = FindOpenCell(map, goal);
        const CellWay cells = SearchCells(map, *startCell, openGoal.value_or(map.FindCell(goal)), longestCost);

        std::vector<glm::vec2> places;
        for (const glm::ivec2 cell : cells.cells)
            places.push_back(map.GetPlace(cell));

        // The real places instead of the middles of their cells.
        if (cells.isComplete && *openGoal == map.FindCell(goal))
        {
            if (places.size() == 1)
                return Way{.points = {start, goal}, .isComplete = true}; // Both in the same cell

            places.back() = goal;
        }
        const bool isStartOpen = *startCell == map.FindCell(start);
        if (isStartOpen)
            places.front() = start;

        Way way{.points = Straighten(map, cells, places), .isComplete = cells.isComplete};
        if (!isStartOpen)
            way.points.insert(way.points.begin(), start);

        return way;
    }

    float CalculateLineCost(const DrivingMap& map, glm::vec2 from, glm::vec2 to)
    {
        constexpr float Never = 2.0f; // The line ends at 1

        const glm::vec2 way = (to - from) / DrivingMap::CellSize;
        glm::ivec2 cell = map.FindCell(from);
        const glm::ivec2 lastCell = map.FindCell(to);
        const glm::vec2 placeInCell = (from - map.GetPlace(cell)) / DrivingMap::CellSize + 0.5f;

        // The shares of the line at which it crosses the next side of a cell along X and along Z.
        glm::ivec2 step(0);
        glm::vec2 stepShare(Never);
        glm::vec2 next(Never);
        for (int axis = 0; axis < 2; ++axis)
            if (way[axis] != 0.0f)
            {
                step[axis] = way[axis] > 0.0f ? 1 : -1;
                stepShare[axis] = 1.0f / std::abs(way[axis]);
                next[axis] = (way[axis] > 0.0f ? 1.0f - placeInCell[axis] : placeInCell[axis]) * stepShare[axis];
            }

        float cost = 0.0f;
        float passed = 0.0f;
        while (true)
        {
            if (!map.IsOnMap(cell) || map.IsClosed(cell))
                return ClosedLine;

            const int axis = next.x < next.y ? 0 : 1;
            const float share = std::min(next[axis], 1.0f);
            cost += map.GetCost(cell) * (share - passed);
            if (share == 1.0f || cell == lastCell)
                break;

            passed = share;
            cell[axis] += step[axis];
            next[axis] += stepShare[axis];
        }

        return cost * glm::distance(from, to);
    }

    float CalculateLength(const Way& way)
    {
        float length = 0.0f;
        for (std::size_t index = 1; index < way.points.size(); ++index)
            length += glm::distance(way.points[index - 1], way.points[index]);

        return length;
    }

    glm::vec2 FindPoint(const Way& way, float length)
    {
        for (std::size_t index = 1; index < way.points.size(); ++index)
        {
            const float pieceLength = glm::distance(way.points[index - 1], way.points[index]);
            if (length < pieceLength)
                return glm::mix(way.points[index - 1], way.points[index], length / pieceLength);

            length -= pieceLength;
        }

        return way.points.back();
    }
}
