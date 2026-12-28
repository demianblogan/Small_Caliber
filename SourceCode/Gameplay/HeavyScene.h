#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/StartPlace.h"

#include <entt/entity/registry.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // --heavy-scene: the test ground with about as many things as a large level will have. It shows how fast the game is then,
    // and is no part of the game. Most things are near the way of MeasuringRun, so that many of them are in the picture.

    // Crates and stones, always at the same places. They leave room for the player and for the tanks below.
    [[nodiscard]] std::vector<Block> CreateHeavySceneBlocks();

    // The same ground and light, but only these blocks on it: there is no room for anything else.
    [[nodiscard]] Level CreateHeavyScene(Level testGround);

    // Of the tanks that drive in circles. No circle touches another one.
    [[nodiscard]] std::vector<StartPlace> CreateHeavySceneTanks();

    // A component of these tanks.
    struct CirclingTank
    {
        float startAngle = 0.0f; // In radians; the tanks do not all look the same way
    };

    // Orders where to drive and where to aim. The time is the one since the start of the level, in seconds.
    void SteerCirclingTanks(entt::registry& registry, double time);
}
