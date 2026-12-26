#pragma once

#include "Renderer/Tape.h"
#include "World/LevelCamera.h"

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
    // the distance. The tape is a closed ring, and its pattern moves around the level; the time is the one since the start of
    // the level, in seconds.
    void AddBorderTape(const World::LevelSize& levelSize, std::span<const glm::vec3> playerPositions,
                       TapeVisibility visibility, double time, std::vector<Renderer::TapePiece>& tape);
}
