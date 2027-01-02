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

    // The mission means this enemy from now on, or no longer if it did. The mission has to have a list of targets.
    void ToggleTarget(Gameplay::Level& level, std::size_t mission, std::size_t enemy);

    // Whether the destruction of this enemy counts for the mission.
    [[nodiscard]] bool IsTarget(const Gameplay::Mission& mission, const Gameplay::EnemyPlace& enemy) noexcept;

    // Targets that are not in the level any more go out of the missions, and enemies that no mission names lose their id.
    void TidyTargets(Gameplay::Level& level);

    // Nothing if no crate is so near.
    [[nodiscard]] std::optional<glm::vec2> FindSupplyCrate(const Gameplay::Level& level, glm::vec2 place, float reach);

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
