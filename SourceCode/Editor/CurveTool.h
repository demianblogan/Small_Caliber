#pragma once

#include "Editor/CurveChanges.h"
#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Gameplay/Level.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Renderer/Camera.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>

namespace SmallCaliber::Editor
{
    // Draws roads, brooks and rivers point by point, and changes those that are there. While the mouse holds something only
    // the lines are seen: the ground follows when it lets go.
    class CurveTool
    {
    public:
        // Nothing is chosen, held or drawn any more.
        void Reset() noexcept;

        // Called once per frame. Returns false if the designer wants to leave the tool.
        [[nodiscard]] bool Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                                  LevelHistory& history);

        // True while a change is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // All curves and the window with the numbers of the chosen one.
        void Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history);

    private:
        // What the left button does as long as it is held.
        enum class Action
        {
            None,
            MovingPoint,
            MovingCurve,
        };

        struct Keys
        {
            bool isShiftHeld = false;
            bool isDeletePressed = false;
            bool isEnterPressed = false;
        };

        void StartDrawing(CurveKind kind);
        void ContinueDrawing(const LevelPainter& painter, const Keys& keys, LevelHistory& history);

        void PressButton(const LevelPainter& painter, const Gameplay::Level& level, bool isShiftHeld);
        void HoldPoint(NewPoint added);
        void Move(const Gameplay::Level& level);
        void Delete(LevelHistory& history);

        // Puts the changed or the new curve into the history if a level can have it, and otherwise says why not.
        void Commit(LevelHistory& history);

        // The chosen curve as it is shown: the changed one or the one of the level.
        [[nodiscard]] Curve GetChosenCurve(const Gameplay::Level& level) const;

        // What the mouse points at, or nothing. The chosen curve comes before the others.
        [[nodiscard]] static std::optional<std::size_t> FindPoint(const LevelPainter& painter, const Curve& curve);
        [[nodiscard]] std::optional<CurveID> FindCurve(const LevelPainter& painter, const Gameplay::Level& level) const;

        void DrawCurves(const LevelPainter& painter, const Gameplay::Level& level) const;
        void DrawChangedCurve(const LevelPainter& painter, const Curve& curve) const;
        void DrawWindow(LevelHistory& history);
        void DrawNumbers(LevelHistory& history);

        Action m_action = Action::None;
        glm::vec2 m_mouseOnGround{0.0f};
        glm::vec2 m_startOnGround{0.0f};
        bool m_isMouseOverLevel = false;

        std::optional<CurveID> m_chosenCurve;
        std::optional<std::size_t> m_chosenPoint;

        // Not in the history yet: the chosen curve with its changes, or a new one that is drawn.
        std::optional<Curve> m_draft;
        bool m_isDrawing = false;

        std::string m_mistake; // Why the last change was not made

        Input::PressDetector m_cancelPress;
        Input::PressDetector m_deletePress;
        Input::PressDetector m_enterPress;
    };
}
