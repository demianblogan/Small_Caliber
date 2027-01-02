#pragma once

#include "Editor/LevelHistory.h"
#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>

namespace SmallCaliber::Editor
{
    // The part of the inspector with the missions of a level and the time for its star.
    class MissionSection
    {
    public:
        // What is pulled at this moment is given up. The chosen mission stays.
        void Reset() noexcept;

        // For another level.
        void ForgetChoice() noexcept;

        // True while a change is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // A new place to reach begins at the middle of the picture, X and Z.
        void Draw(LevelHistory& history, glm::vec2 middleOfPicture);

    private:
        void DrawList(const Gameplay::Level& level, bool isAdditional);
        void DrawButtons(LevelHistory& history);
        void DrawMission(LevelHistory& history, glm::vec2 middleOfPicture);
        void DrawStarTime(LevelHistory& history);

        std::optional<std::size_t> m_chosenMission;

        std::optional<int> m_newStarSeconds; // Not in the history yet
    };
}
