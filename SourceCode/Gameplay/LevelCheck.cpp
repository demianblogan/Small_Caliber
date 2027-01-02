#include "Gameplay/LevelCheck.h"

#include "Gameplay/DrivingMap.h"
#include "Gameplay/GroundShapes.h"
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
#include <format>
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
            FootprintPart shape;      // In the world
            bool canBeFelled = false; // By every tank that drives against it
            bool isBarrier = false;   // The player shoots it to pieces, but an enemy does not
        };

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
                        .canBeFelled = traits.size == PlantSize::SmallTree,
                    });
            for (const PropPlace& prop : surroundings.props)
                for (const FootprintPart& part : PlaceFootprint(prop))
                    surroundings.obstacles.push_back(Obstacle{
                        .name = PropNames[std::to_underlying(prop.kind)], .shape = part, .isBarrier = IsBarrier(prop.kind)});
            for (const Block& block : level.blocks)
                surroundings.obstacles.push_back(Obstacle{.name = "Block",
                                                          .shape = {.middle = glm::vec2(block.x, block.z),
                                                                    .size = glm::vec2(block.size.x, block.size.z),
                                                                    .heading = glm::radians(block.headingInDegrees)}});

            return surroundings;
        }

        // The DrivingMap of a level that nobody has changed yet. Only the player can clear the barriers.
        DrivingMap CreateDrivingMap(const Surroundings& surroundings, bool areBarriersClosed)
        {
            DrivingMap map(surroundings.border, surroundings.deepWater);
            for (const Obstacle& obstacle : surroundings.obstacles)
                if (!obstacle.canBeFelled && (!obstacle.isBarrier || areBarriersClosed))
                    map.Add(Hindrance::Closed, obstacle.shape);

            return map;
        }

        // Everything that a tank reaches from a place.
        class ReachedCells
        {
        public:
            ReachedCells(const DrivingMap& map, glm::vec2 start)
                : m_map(map)
                , m_areReached(static_cast<std::size_t>(map.GetCellCount().x) * static_cast<std::size_t>(map.GetCellCount().y))
            {
                std::vector<glm::ivec2> open;
                const auto visit = [&](glm::ivec2 cell)
                {
                    if (m_map.IsOnMap(cell) && !m_map.IsClosed(cell) && !m_areReached[GetIndex(cell)])
                    {
                        m_areReached[GetIndex(cell)] = true;
                        open.push_back(cell);
                    }
                };

                visit(m_map.FindCell(start));
                while (!open.empty())
                {
                    const glm::ivec2 cell = open.back();
                    open.pop_back();
                    for (const glm::ivec2 step : {glm::ivec2(1, 0), glm::ivec2(-1, 0), glm::ivec2(0, 1), glm::ivec2(0, -1)})
                        visit(cell + step);
                }
            }

            [[nodiscard]] bool Contains(glm::vec2 place, float tolerance) const
            {
                const auto cells = static_cast<int>(std::ceil(tolerance / DrivingMap::CellSize));
                for (int row = -cells; row <= cells; ++row)
                    for (int column = -cells; column <= cells; ++column)
                    {
                        const glm::ivec2 cell = m_map.FindCell(place) + glm::ivec2(column, row);
                        if (m_map.IsOnMap(cell) && m_areReached[GetIndex(cell)] &&
                            glm::distance(m_map.GetPlace(cell), place) <= tolerance)
                            return true;
                    }

                return false;
            }

        private:
            [[nodiscard]] std::size_t GetIndex(glm::ivec2 cell) const
            {
                return static_cast<std::size_t>(cell.y) * static_cast<std::size_t>(m_map.GetCellCount().x) +
                       static_cast<std::size_t>(cell.x);
            }

            const DrivingMap& m_map;
            std::vector<bool> m_areReached;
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
        void CheckOpenSides(const Level& level, const ReachedCells& reached, std::vector<LevelProblem>& problems)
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
                        reached.Contains(place, DrivingMap::Reach + DrivingMap::CellSize))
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

        // From the place of the tank: a route goes through all of its points.
        void CheckRoutes(const Level& level, const DrivingMap& map, std::vector<LevelProblem>& problems)
        {
            for (const EnemyPlace& enemy : level.enemies)
            {
                if (enemy.route.empty())
                    continue;

                const ReachedCells reached(map, enemy.place);
                for (const glm::vec2 point : enemy.route)
                    if (!reached.Contains(point, DrivingMap::CellSize))
                        problems.push_back(
                            LevelProblem{std::format("The enemy at {} cannot drive to the point {} of its route",
                                                     Format(enemy.place), Format(point)),
                                         point});
            }
        }

        // The editor shows two lists, so each has its own numbers.
        std::vector<std::string> NameMissions(const Level& level)
        {
            int mainCount = 0;
            int additionalCount = 0;
            std::vector<std::string> names;
            for (const Mission& mission : level.missions)
                names.push_back(mission.isAdditional ? std::format("The additional mission {}", ++additionalCount)
                                                     : std::format("The main mission {}", ++mainCount));

            return names;
        }

        void CheckMissions(const Level& level, std::vector<LevelProblem>& problems)
        {
            const std::vector<std::string> names = NameMissions(level);
            for (std::size_t index = 0; index < names.size(); ++index)
            {
                const Mission& mission = level.missions[index];
                const std::string& name = names[index];
                if (!mission.type.has_value())
                    problems.push_back(LevelProblem{.message = name + " has no type"});
                if (mission.text.empty())
                    problems.push_back(LevelProblem{.message = name + " has no text"});
                else if (!level.texts.contains(mission.text))
                    problems.push_back(LevelProblem{
                        .message = std::format("{} has the text \"{}\", which is not in Texts.json", name, mission.text)});

                const bool hasTargets = mission.targets.has_value() ? !mission.targets->empty() : !level.enemies.empty();
                if (mission.type == MissionType::DestroyTargets && !hasTargets)
                    problems.push_back(LevelProblem{.message = name + " has no targets"});
            }

            // A level without any missions is only for trying things out.
            if (!level.missions.empty() && !std::ranges::contains(level.missions, false, &Mission::isAdditional))
                problems.push_back(LevelProblem{.message = "There is no main mission, so nobody can win"});
        }

        // The player has to come into the circle, and not to its middle: a crate stands there.
        void CheckMissionPlaces(const Level& level, const ReachedCells& reached, std::vector<LevelProblem>& problems)
        {
            const std::vector<std::string> names = NameMissions(level);
            for (std::size_t index = 0; index < names.size(); ++index)
                if (const Mission& mission = level.missions[index];
                    mission.type == MissionType::ReachPlace && !reached.Contains(mission.place, mission.radius))
                    problems.push_back(
                        LevelProblem{names[index] + " has a place that the player cannot reach", mission.place});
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
        CheckMissions(level, problems);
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

        const DrivingMap map = CreateDrivingMap(surroundings, false);
        const ReachedCells reached(map, level.playerPlace);
        for (std::size_t index = 1; index < starts.size(); ++index)
            if (areFree[index] && !reached.Contains(starts[index].place, DrivingMap::CellSize))
                problems.push_back(
                    LevelProblem{std::format("{} cannot be reached by the player", starts[index].name), starts[index].place});
        CheckMissionPlaces(level, reached, problems);
        CheckOpenSides(level, reached, problems);
        CheckRoutes(level, CreateDrivingMap(surroundings, true), problems);

        return problems;
    }
}
