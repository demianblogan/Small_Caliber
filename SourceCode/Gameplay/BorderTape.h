#pragma once

#include "Gameplay/Level.h"
#include "Renderer/Tape.h"

#include <glm/vec3.hpp>

#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // When the tape at the edge of the level is seen.
    enum class TapeVisibility
    {
        NearPlayers,
        Always,
    };

    // Describes the tape around the level that says where tanks cannot go. Near a player it is clear, and it fades out with
    // the distance. The tape follows the border around all its corners and leaves out the sides that have none; its pattern
    // moves around the level. The time is the one since the start of the level, in seconds.
    void AddBorderTape(std::span<const BorderCorner> border, std::span<const glm::vec3> playerPositions,
                       TapeVisibility visibility, double time, std::vector<Renderer::TapePiece>& tape);
}
