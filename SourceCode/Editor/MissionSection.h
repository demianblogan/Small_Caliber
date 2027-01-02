#pragma once

#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>

namespace SmallCaliber::Editor
{
    // The part of the inspector with the missions of a level and the time for its star. It also shows the chosen mission on
    // the level, where its place can be pulled and its targets can be clicked.
    class MissionSection
    {
    public:
        // What is pulled at this moment is given up. The chosen mission stays.
        void Reset() noexcept;

        void ForgetChoice() noexcept;
        [[nodiscard]] bool IsAnyChosen() const noexcept;

        // True while a change is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // Called once per frame as long as nobody else changes the level. Returns true if the mouse belongs to a mission. With
        // Shift a place is not drawn to a supply crate.
        [[nodiscard]] bool Update(const LevelPainter& painter, glm::vec2 mouseOnGround, bool isMouseOverLevel, bool isFree,
                                  LevelHistory& history);

        // The mouse pulls a place or its circle.
        [[nodiscard]] bool IsPulling() const noexcept;

        // Once after a mission with a place was chosen in the list: the camera should go there.
        [[nodiscard]] std::optional<glm::vec2> TakeShownPlace() noexcept;

        // The places and the targets on the level.
        void DrawOnLevel(const LevelPainter& painter, const Gameplay::Level& level) const;

        // A new place to reach begins at the middle of the picture, X and Z.
        void Draw(LevelHistory& history, glm::vec2 middleOfPicture);

    private:
        // What the left button does as long as it is held.
        enum class Action
        {
            None,
            MovingPlace,
            ChangingRadius,
        };

        // What the mouse points at.
        struct Hovered
        {
            enum class Kind
            {
                Place,  // The middle of a mission
                Circle, // Of the chosen mission
                Target, // An enemy that can become one of the chosen mission, or does not have to be one any longer
            };

            Kind kind = Kind::Place;
            std::size_t index = 0; // Of the mission or of the enemy
        };

        [[nodiscard]] std::optional<Hovered> FindHovered(const LevelPainter& painter, const Gameplay::Level& level) const;
        void Pull(const Gameplay::Level& level, bool isFree);

        // As it is shown: the chosen one may be changed but not in the history yet.
        [[nodiscard]] const Gameplay::Mission& GetMission(const Gameplay::Level& level, std::size_t index) const;
        void CommitMission(LevelHistory& history);

        void Choose(const Gameplay::Level& level, std::size_t mission);

        // After an undo the chosen one may be gone.
        void ForgetMissingMission(const Gameplay::Level& level) noexcept;

        void DrawList(const Gameplay::Level& level, bool isAdditional);
        void DrawButtons(LevelHistory& history);
        void DrawMission(LevelHistory& history, glm::vec2 middleOfPicture);
        void DrawPlace(const Gameplay::Level& level);
        void DrawStarTime(LevelHistory& history);

        std::optional<std::size_t> m_chosenMission;

        Action m_action = Action::None;
        glm::vec2 m_mouseOnGround{0.0f};
        glm::vec2 m_grip{0.0f}; // From the mouse to the middle of the place when it was taken
        bool m_isMouseOverLevel = false;
        std::optional<glm::vec2> m_shownPlace;

        // Not in the history yet.
        std::optional<Gameplay::Mission> m_newMission; // Instead of the chosen one
        std::optional<int> m_newStarSeconds;
    };
}
