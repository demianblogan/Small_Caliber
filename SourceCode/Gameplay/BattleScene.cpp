#include "Gameplay/BattleScene.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>

namespace SmallCaliber::Gameplay
{
    Level CreateBattle(Level level)
    {
        // From the player, in meters. All of them are in the picture, and nobody stands in the line of fire of another one.
        constexpr std::array Rows{-11.0f, 0.0f, 10.0f};
        constexpr std::array Columns{-19.0f, -12.5f, -6.5f, 6.5f, 12.5f, 19.0f};
        constexpr float ClearedRadius = 26.0f;

        const glm::vec2 middle = level.playerPlace;
        const auto isInTheWay = [middle](const auto& thing)
        { return glm::distance(glm::vec2(thing.x, thing.z), middle) < ClearedRadius; };
        std::erase_if(level.plants, isInTheWay);
        std::erase_if(level.props, isInTheWay);
        std::erase_if(level.fences, isInTheWay);
        std::erase_if(level.blocks, isInTheWay);
        std::erase_if(level.groves, [middle](const Grove& grove)
                      { return glm::distance(grove.place, middle) < ClearedRadius + std::min(grove.radii.x, grove.radii.y); });

        level.missions.clear(); // The battle has no end
        level.enemies.clear();
        for (const float row : Rows)
            for (const float column : Columns)
                level.enemies.push_back(EnemyPlace{
                    .place = middle + glm::vec2(column, row),
                    .headingInDegrees = glm::degrees(glm::atan(column, row)), // To the player, 0 is up on the screen
                });

        return level;
    }
}
