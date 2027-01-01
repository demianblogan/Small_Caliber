#include "Gameplay/Enemy.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    TEST(EnemyTests, EveryKindGetsItsOwnNumbers)
    {
        entt::registry registry;
        const auto add = [&](EnemyKind kind)
        {
            const entt::entity tank = registry.create();
            registry.emplace<Enemy>(tank, Enemy{.kind = kind});
            registry.emplace<TankDrive>(tank);

            return tank;
        };
        const entt::entity scout = add(EnemyKind::Scout);
        const entt::entity grunt = add(EnemyKind::Grunt);
        const entt::entity player = registry.create();
        registry.emplace<TankDrive>(player);

        SetEnemyHandling(registry, std::array{TankHandling{.maxSpeed = 6.0f}, TankHandling{.maxSpeed = 4.0f}});

        EXPECT_FLOAT_EQ(registry.get<TankDrive>(scout).handling.maxSpeed, 6.0f);
        EXPECT_FLOAT_EQ(registry.get<TankDrive>(grunt).handling.maxSpeed, 4.0f);
        EXPECT_EQ(registry.get<TankDrive>(player).handling, TankHandling{});
    }

    TEST(EnemyTests, RangesAreThoseOfTheKindOrItsOwnOnTheLevel)
    {
        entt::registry registry;
        const entt::entity usual = registry.create();
        registry.emplace<Enemy>(usual, Enemy{.kind = EnemyKind::Grunt});
        registry.emplace<EnemySenses>(usual);
        const entt::entity special = registry.create();
        registry.emplace<Enemy>(special, Enemy{.ownRanges = EnemyRanges{.sightRadius = 10.0f, .pursuitRadius = 50.0f}});
        registry.emplace<EnemySenses>(special);

        const EnemyRanges grunt{.sightRadius = 20.0f, .engineRadius = 8.0f, .shotRadius = 30.0f, .pursuitRadius = 40.0f};
        SetEnemyRanges(registry, std::array{EnemyRanges{}, grunt}, SenseConditions{.sight = 50, .hearing = 70});

        const EnemyRanges& usualRanges = registry.get<EnemySenses>(usual).ranges;
        EXPECT_FLOAT_EQ(usualRanges.sightRadius, 10.0f);
        EXPECT_FLOAT_EQ(usualRanges.engineRadius, 5.6f);
        EXPECT_FLOAT_EQ(usualRanges.shotRadius, 21.0f);
        EXPECT_FLOAT_EQ(usualRanges.pursuitRadius, 40.0f);
        EXPECT_FLOAT_EQ(registry.get<EnemySenses>(special).ranges.sightRadius, 5.0f);
        EXPECT_FLOAT_EQ(registry.get<EnemySenses>(special).ranges.pursuitRadius, 50.0f);
    }

    TEST(EnemyTests, IdleCrewLooksAroundCalmlyAndNeverBehind)
    {
        constexpr float TickSeconds = 1.0f / 60.0f;
        constexpr int TickCount = 60 * 60;
        constexpr float HullHeading = 1.0f;

        entt::registry registry;
        const entt::entity tank = registry.create();
        registry.emplace<World::Placement>(tank, World::Placement{.position = {5.0f, 0.0f, 7.0f}, .heading = HullHeading});
        registry.emplace<TankDrive>(tank);
        registry.emplace<LookingAround>(tank);
        const TankTurret& turret =
            registry.emplace<TankTurret>(tank, TankTurret{.heading = HullHeading, .previousHeading = HullHeading});

        Core::RandomGenerator random;
        float lowest = 0.0f;
        float highest = 0.0f;
        float largestStep = 0.0f;
        int restingTicks = 0;
        for (int tick = 0; tick < TickCount; ++tick)
        {
            LookAround(registry, TickSeconds, random);
            TurnTurrets(registry, TickSeconds);

            const float angle = turret.heading - HullHeading;
            const float step = std::abs(turret.heading - turret.previousHeading);
            lowest = std::min(lowest, angle);
            highest = std::max(highest, angle);
            largestStep = std::max(largestStep, step);
            if (step < 0.0001f)
                ++restingTicks;
        }

        // To both sides, but not behind.
        EXPECT_LT(lowest, glm::radians(-30.0f));
        EXPECT_GT(highest, glm::radians(30.0f));
        EXPECT_GT(lowest, glm::radians(-111.0f));
        EXPECT_LT(highest, glm::radians(111.0f));

        EXPECT_LT(largestStep, glm::radians(61.0f) * TickSeconds);
        EXPECT_GT(restingTicks, TickCount / 3);
        EXPECT_LT(restingTicks, TickCount * 9 / 10);
    }
}
