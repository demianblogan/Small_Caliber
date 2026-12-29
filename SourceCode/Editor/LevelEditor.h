#pragma once

#include "Editor/EditorCamera.h"
#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Editor/SelectTool.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Renderer/Camera.h"
#include "Renderer/Scene.h"

#include <glm/vec3.hpp>

#include <optional>
#include <string_view>

namespace SmallCaliber::Editor
{
    // The editor of the levels. While it is open, the level stands still as at its start, or the designer drives through it.
    // Only for us: the game opens it only in the folder of the project.
    class LevelEditor
    {
    public:
        // The camera begins at the point. What was done to the level before cannot be undone here.
        void Open(Gameplay::Level level, const glm::vec3& point);
        void Close() noexcept;

        // The file of the level was read again: the camera stays where it is.
        void SetLevel(Gameplay::Level level);

        [[nodiscard]] bool IsOpen() const noexcept;
        [[nodiscard]] bool IsEditing() const noexcept; // Open and not driving

        // Reads the keys and the mouse. Called once per frame, after Platform::DebugInterface::StartFrame().
        // The session must show the level of the editor.
        void Update(const Input::InputDevices& devices, float aspectRatio, float seconds, Gameplay::GameSession& session);

        // The level once after every change. The session has to be built again with it before the next Update().
        [[nodiscard]] std::optional<Gameplay::Level> TakeChangedLevel();

        // True once after everything that puts the level back to its start.
        [[nodiscard]] bool TakeRestart() noexcept;

        // Shows the level as the editor sees it instead of the player, also the settings of the picture.
        void ChangeScene(Renderer::Scene& scene, float aspectRatio) const;

        // The bar and everything that lies over the level.
        void Draw(std::string_view levelName, float aspectRatio, Gameplay::GameSession& session);

    private:
        enum class Mode
        {
            Closed,
            Editing,
            Driving,
        };

        void SwitchTo(Mode mode) noexcept;
        void MoveCamera(const Input::InputDevices& devices, float aspectRatio, float seconds);
        void DrawBar(std::string_view levelName, float aspectRatio);
        void DrawPlayerView(const LevelPainter& painter, float aspectRatio) const;

        Mode m_mode = Mode::Closed;
        bool m_isRestartNeeded = false;
        bool m_isViewFast = true;
        LevelHistory m_history;
        SelectTool m_selectTool;
        EditorCamera m_camera;
        std::optional<glm::vec3> m_heldPoint; // The point of the ground that the mouse pulls

        Input::PressDetector m_drivePress;
        Input::PressDetector m_gameViewPress;
        Input::PressDetector m_wholeLevelPress;
        Input::PressDetector m_fastViewPress;
    };
}
