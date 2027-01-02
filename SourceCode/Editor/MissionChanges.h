#pragma once

#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <vector>

namespace SmallCaliber::Editor
{
    // A mission keeps only what its type needs. A place to reach begins at the given one.
    void SetMissionType(Gameplay::Mission& mission, Gameplay::MissionType type, glm::vec2 place);

    enum class MissionDirection
    {
        Up,
        Down,
    };

    // The next mission in this direction that is a main one like this, or an additional one like this: the two lists are
    // shown apart, and their order is independent. Nothing at the end of the list.
    [[nodiscard]] std::optional<std::size_t> FindNextMission(const std::vector<Gameplay::Mission>& missions,
                                                             std::size_t mission, MissionDirection direction);
}
