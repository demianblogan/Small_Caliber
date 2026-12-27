#include "Gameplay/HeavyScene.h"

#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr std::size_t BlockCount = 300;

        // In meters. A circle has a radius of about two meters, and the hull reaches out of it.
        constexpr float RoomOfTank = 4.6f;

        // The random numbers of the standard library are the same everywhere, but not what it makes of them.
        class PlaceGenerator
        {
        public:
            float Generate(float low, float high)
            {
                constexpr float Largest = static_cast<float>(std::mt19937::max());

                return low + (high - low) * static_cast<float>(m_engine()) / Largest;
            }

        private:
            std::mt19937 m_engine{1};
        };

        // The way of the player goes from the middle to the upper edge and then to the left.
        bool IsOnWayOfPlayer(const glm::vec2& place)
        {
            const bool isOnWayUp = place.x > -9.0f && place.x < 4.0f && place.y < 5.0f;
            const bool isOnWayLeft = place.x > -32.0f && place.x < 4.0f && place.y < -22.0f;

            return isOnWayUp || isOnWayLeft;
        }
    }

    std::vector<StartPlace> CreateHeavySceneTanks()
    {
        constexpr std::array Columns{-47.0f, -37.0f, -27.0f, -17.0f, 9.0f, 19.0f};
        constexpr std::array Rows{-16.0f, -6.0f, 4.0f, 14.0f, 24.0f};

        std::vector<StartPlace> places;
        for (const float z : Rows)
            for (const float x : Columns)
                places.push_back(StartPlace{.position = glm::vec3(x, 0.0f, z)});

        return places;
    }

    std::vector<Block> CreateHeavySceneBlocks()
    {
        // In linear numbers.
        constexpr std::array Colors{glm::vec3(0.330f, 0.190f, 0.075f), glm::vec3(0.300f, 0.285f, 0.260f),
                                    glm::vec3(0.360f, 0.110f, 0.050f)};

        const std::vector<StartPlace> tanks = CreateHeavySceneTanks();
        PlaceGenerator generator;
        std::vector<Block> blocks;
        while (blocks.size() < BlockCount)
        {
            const glm::vec2 place(generator.Generate(-52.0f, 34.0f), generator.Generate(-29.0f, 29.0f));
            const float width = generator.Generate(0.7f, 1.5f);
            const Block block{
                .x = place.x,
                .z = place.y,
                .size = glm::vec3(width, generator.Generate(0.6f, 1.8f), width),
                .headingInDegrees = generator.Generate(0.0f, 90.0f),
                .color = Colors[blocks.size() % Colors.size()],
            };

            const bool isNearTank = std::ranges::any_of(
                tanks, [&place](const StartPlace& tank)
                { return glm::distance(place, glm::vec2(tank.position.x, tank.position.z)) < RoomOfTank + 1.0f; });
            const bool isNearBlock = std::ranges::any_of(
                blocks, [&](const Block& other)
                { return glm::distance(place, glm::vec2(other.x, other.z)) < (width + other.size.x) * 0.75f; });
            if (!isNearTank && !isNearBlock && !IsOnWayOfPlayer(place))
                blocks.push_back(block);
        }

        return blocks;
    }

    void SteerCirclingTanks(entt::registry& registry, double time)
    {
        constexpr double TurnSpeed = 1.6; // In radians per second
        constexpr float PartOfSpeed = 0.4f;
        constexpr float AimDistance = 10.0f;

        for (const auto [entity, circle, placement, drive, turret] :
             registry.view<const CirclingTank, const World::Placement, TankDrive, TankTurret>().each())
        {
            const auto angle = static_cast<float>(circle.startAngle + time * TurnSpeed);
            const glm::vec2 direction(std::cos(angle), std::sin(angle));
            drive.moveDirection = direction * PartOfSpeed;

            // The other way around, so that everything on the tank moves. Up on the screen is -Z.
            turret.aimPoint = placement.position + glm::vec3(direction.x, 0.0f, direction.y) * AimDistance;
        }
    }
}
