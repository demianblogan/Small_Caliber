#pragma once

#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Editor/RouteTool.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelItems.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Renderer/Camera.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <cstddef>
#include <optional>
#include <vector>

namespace SmallCaliber::Editor
{
    // Chooses things of the level, moves, turns and resizes them, copies and deletes them. The left button of the mouse and
    // the keys belong to it.
    //
    // While the mouse holds something, only the things themselves move. The change goes into the history when the button is
    // released, and then the level is built again with its ground, its water and its groves.
    class SelectTool
    {
    public:
        // Nothing is selected any more.
        void Reset() noexcept;

        // Called once per frame. The aspect ratio of the picture is width / height.
        void Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                    LevelHistory& history, Gameplay::GameSession& session);

        // The mouse belongs to another tool in this frame: nothing is marked under it.
        void Rest() noexcept;

        // True while a change is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // Also what is selected goes back. Nothing happens if there is nothing to undo or to redo.
        void Undo(LevelHistory& history);
        void Redo(LevelHistory& history);

        // Marks what is selected and shows its numbers in the inspector, where they can be changed.
        void Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history, Gameplay::GameSession& session);

        [[nodiscard]] const Selection& GetSelection() const noexcept;

        // The level as it is shown now.
        [[nodiscard]] const Gameplay::Level& GetShownLevel(const LevelHistory& history) const;

    private:
        // What the left button does as long as it is held, or the key R.
        enum class Action
        {
            None,
            Pressing, // On a thing. It is moved as soon as the mouse moves
            Moving,
            Turning,
            Growing,
            Framing, // Pulls a frame around things
        };

        // The yellow circle around everything that is selected. It turns the things, and the handle on it changes their size.
        struct Ring
        {
            glm::vec2 middle{0.0f}; // X and Z
            float radius = 0.0f;
        };

        [[nodiscard]] bool IsSelected(const Gameplay::LevelItem& item) const;
        [[nodiscard]] bool IsAnyGrowing(const Gameplay::Level& level) const;

        // On the ground, one or more for every item.
        [[nodiscard]] static std::vector<std::vector<glm::vec3>> FindOutlines(const Gameplay::Level& level,
                                                                              const Gameplay::LevelItem& item,
                                                                              const Gameplay::GameSession& session);

        // Nothing if nothing is selected.
        [[nodiscard]] std::optional<Ring> FindRing(const Gameplay::Level& level, const Gameplay::GameSession& session) const;

        // The number of the enemy if nothing else is selected.
        [[nodiscard]] std::optional<std::size_t> FindOnlyEnemy() const;

        void UseKeys(const Input::InputDevices& devices, bool areTaken, LevelHistory& history, Gameplay::GameSession& session);
        void PressButton(const LevelPainter& painter, bool isAdding, const LevelHistory& history,
                         const Gameplay::GameSession& session);
        void Continue(bool isShiftHeld, const LevelHistory& history, Gameplay::GameSession& session);
        void Finish(const LevelPainter& painter, bool isAdding, LevelHistory& history);

        void StartAction(Action action, const Gameplay::Level& level);
        void SelectInFrame(const LevelPainter& painter, bool isAdding, const Gameplay::Level& level);

        // Shows the selected things as they are in the level, which is not in the history yet.
        void Show(Gameplay::Level level, const LevelHistory& history, Gameplay::GameSession& session);
        void Cancel(const LevelHistory& history, Gameplay::GameSession& session);
        void Commit(LevelHistory& history);

        void Duplicate(LevelHistory& history);

        // What was copied stays until something else is copied, also when another level is opened.
        void Copy(const Gameplay::Level& level);
        void Paste(LevelHistory& history);

        void Delete(LevelHistory& history);
        void TakeApart(LevelHistory& history, const Gameplay::GameSession& session);

        void DrawMarks(const LevelPainter& painter, const LevelHistory& history, const Gameplay::GameSession& session) const;
        void DrawInspector(LevelHistory& history, Gameplay::GameSession& session);
        void DrawButtons(LevelHistory& history, const Gameplay::GameSession& session);

        // Fields for the numbers of the only selected thing. Returns true if the level was changed.
        [[nodiscard]] bool DrawNumbers(Gameplay::Level& level, const Gameplay::GameSession& session);

        Selection m_selection;
        std::optional<Gameplay::LevelItem> m_hovered;
        RouteTool m_routeTool;

        // Only the copied things, and where they are in the lists of this level.
        Gameplay::Level m_copiedLevel;
        Selection m_copiedItems;

        Action m_action = Action::None;
        bool m_isTurningByKey = false;
        std::optional<Gameplay::Level> m_changedLevel;

        glm::vec2 m_mouseOnGround{0.0f}; // X and Z
        glm::vec2 m_startOnGround{0.0f}; // Where the action has begun
        glm::vec2 m_middle{0.0f};        // Of the things at that moment
        ImVec2 m_startOnScreen;

        Input::PressDetector m_turnPress;
        Input::PressDetector m_duplicatePress;
        Input::PressDetector m_copyPress;
        Input::PressDetector m_pastePress;
        Input::PressDetector m_deletePress;
        Input::PressDetector m_cancelPress;
    };
}
