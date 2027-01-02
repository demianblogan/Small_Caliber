#pragma once

#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <optional>
#include <string>
#include <vector>

namespace SmallCaliber::Gameplay
{
    struct LevelProblem
    {
        std::string message;
        std::optional<glm::vec2> place; // Where to look, if it belongs to a place
    };

    // Looks for what a level file allows but a player must never meet. Returns every mistake:
    // - a tank starts inside of a thing, in deep water, at the border or in another tank;
    // - the player cannot drive to an enemy;
    // - a plant, or a thing that is neither a rock nor a bridge, stands in the water;
    // - a tank can drive up to a side of the border that has no tape, so it would stop at nothing;
    // - a mission has no type, no text or no targets, so the game leaves it out;
    // - there are missions, but no main one;
    // - the player cannot come to the place of a mission.
    //
    // Small trees do not close a way, because a tank fells them.
    [[nodiscard]] std::vector<LevelProblem> CheckLevel(const Level& level);
}
