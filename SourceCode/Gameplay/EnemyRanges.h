#pragma once

#include "Gameplay/NumberProperty.h"

#include <glm/trigonometric.hpp>

#include <array>

namespace SmallCaliber::Gameplay
{
    // How far an enemy notices something, and how far it leaves its post. In meters. Every kind has its own numbers, see
    // TankBalance, and a single enemy of a level may have others.
    struct EnemyRanges
    {
        // The crew sees the player in front of the barrel, in a sector with this angle, if nothing high is between them.
        float sightRadius = 18.0f;
        float sightAngle = glm::radians(100.0f);

        // All around, the crew hears the engine of the player, also through a wall.
        float engineRadius = 6.0f;

        // And from here it hears a shot of the player, or the explosion of its shell.
        float shotRadius = 25.0f;

        // How far from its post it goes to look after a noise, and how far it chases a player that it sees. The post is the
        // place where it stands, or its route.
        float postRadius = 15.0f;
        float pursuitRadius = 30.0f;

        [[nodiscard]] bool operator==(const EnemyRanges&) const = default;
    };

    using EnemyRangeProperty = NumberProperty<EnemyRanges>;

    inline constexpr std::array EnemyRangeProperties{
        EnemyRangeProperty{.key = "sight_radius", .value = &EnemyRanges::sightRadius, .min = 0.0f, .max = 60.0f},
        EnemyRangeProperty{.key = "sight_angle_degrees",
                           .value = &EnemyRanges::sightAngle,
                           .min = 10.0f,
                           .max = 360.0f,
                           .unit = glm::radians(1.0f)},
        EnemyRangeProperty{.key = "engine_hearing_radius", .value = &EnemyRanges::engineRadius, .min = 0.0f, .max = 60.0f},
        EnemyRangeProperty{.key = "shot_hearing_radius", .value = &EnemyRanges::shotRadius, .min = 0.0f, .max = 100.0f},
        EnemyRangeProperty{.key = "post_radius", .value = &EnemyRanges::postRadius, .min = 0.0f, .max = 100.0f},
        EnemyRangeProperty{.key = "pursuit_radius", .value = &EnemyRanges::pursuitRadius, .min = 0.0f, .max = 200.0f},
    };

    // How well everybody sees and hears on a level: at night and in rain it is less. In percent.
    struct SenseConditions
    {
        static constexpr int Min = 10;
        static constexpr int Max = 200;

        int sight = 100;
        int hearing = 100;

        [[nodiscard]] bool operator==(const SenseConditions&) const = default;
    };

    // The ranges as they are on such a level.
    [[nodiscard]] EnemyRanges ApplyConditions(const EnemyRanges& ranges, const SenseConditions& conditions);
}
