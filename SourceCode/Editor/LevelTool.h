#pragma once

#include "Editor/BorderChanges.h"
#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Editor/MissionSection.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelCheck.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Renderer/Camera.h"
#include "Renderer/SceneLight.h"

#include <glm/vec2.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace SmallCaliber::Editor
{
    // Changes what belongs to the whole level: its title, its missions, its border, its land and its light. It also says what
    // is wrong with the level.
    class LevelTool
    {
    public:
        // Nothing is chosen or held any more.
        void Reset() noexcept;

        // Another level is open.
        void StartLevel() noexcept;

        // The level has become another one: what the check has found may be wrong now.
        void ForgetProblems() noexcept;

        // Called once per frame. Returns true if the mouse and the keys of this frame belong to the border, and nobody else
        // may use them.
        [[nodiscard]] bool Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                                  LevelHistory& history);

        // True while a change is not in the history yet. Nothing else may touch the level then.
        [[nodiscard]] bool IsChanging() const noexcept;

        // The light while it is being changed, otherwise nothing.
        [[nodiscard]] const std::optional<Renderer::SceneLight>& GetNewLight() const noexcept;

        // While they are being changed, the new ones, otherwise those of the level.
        [[nodiscard]] Gameplay::SenseConditions GetSenseConditions(const Gameplay::Level& level) const;

        // Once after the designer has clicked on a problem or on a mission with a place: the camera should go there.
        [[nodiscard]] std::optional<glm::vec2> TakeShownPlace() noexcept;

        // The same for the land outside of the border, in meters.
        [[nodiscard]] int GetLandMargin(const Gameplay::Level& level) const noexcept;

        // The border, the tanks and everything else in the inspector.
        void Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history);

    private:
        // What the left button does as long as it is held.
        enum class Action
        {
            None,
            MovingCorner,
            MovingSide,
        };

        void PressButton(const LevelPainter& painter, const Gameplay::Level& level);
        void Move(const Gameplay::Level& level, bool isFree);
        void Finish(LevelHistory& history);

        // Puts the border into the history if a level can have it, and otherwise says why not.
        void CommitBorder(LevelHistory& history, Border border);
        void RemoveChosenCorner(LevelHistory& history);

        // The border as it is shown: the changed one or the one of the level.
        [[nodiscard]] const Border& GetBorder(const Gameplay::Level& level) const noexcept;

        // What the mouse points at, or nothing.
        [[nodiscard]] static std::optional<std::size_t> FindCorner(const LevelPainter& painter, const Border& border);
        [[nodiscard]] std::optional<std::size_t> FindSide(const LevelPainter& painter, const Border& border) const;

        void DrawBorder(const LevelPainter& painter, const Gameplay::Level& level) const;
        static void DrawTanks(const LevelPainter& painter, const Gameplay::Level& level);
        void DrawInspector(LevelHistory& history, glm::vec2 middleOfPicture);
        void DrawTitle(LevelHistory& history);
        void DrawBorderNumbers(LevelHistory& history);
        void DrawLand(LevelHistory& history);
        void DrawLight(LevelHistory& history);
        void DrawSenseConditions(LevelHistory& history);
        void DrawProblems(const LevelHistory& history);

        Action m_action = Action::None;
        glm::vec2 m_mouseOnGround{0.0f};
        glm::vec2 m_startOnGround{0.0f};
        bool m_isMouseOverLevel = false;

        // At most one of them. A side has the number of its first corner.
        std::optional<std::size_t> m_chosenCorner;
        std::optional<std::size_t> m_chosenSide;

        // Not in the history yet.
        std::optional<Border> m_newBorder;
        std::optional<int> m_newLandMargin;
        std::optional<Renderer::SceneLight> m_newLight;
        std::optional<Gameplay::SenseConditions> m_newConditions;

        static constexpr std::size_t MaxTitleLength = 64;
        std::array<char, MaxTitleLength> m_title{};
        bool m_isTitleTyped = false;

        MissionSection m_missionSection;

        std::string m_mistake;                                         // Why the last change of the border was not made
        std::optional<std::vector<Gameplay::LevelProblem>> m_problems; // Empty before the check
        std::optional<std::size_t> m_shownProblem;
        bool m_isCameraNeeded = false;

        Input::PressDetector m_cancelPress;
        Input::PressDetector m_deletePress;
    };
}
