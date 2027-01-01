#pragma once

#include "Editor/CatalogPictures.h"
#include "Editor/CurveTool.h"
#include "Editor/EditorCamera.h"
#include "Editor/FileTool.h"
#include "Editor/GroundTool.h"
#include "Editor/LevelDocument.h"
#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Editor/LevelTool.h"
#include "Editor/PlaceTool.h"
#include "Editor/RangeView.h"
#include "Editor/SelectTool.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelCatalog.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Platform/Window.h"
#include "Renderer/Camera.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"

#include <glm/vec3.hpp>

#include <expected>
#include <optional>
#include <string>

namespace SmallCaliber::Editor
{
    // The editor of the levels. While it is open, the level stands still as at its start, or the designer drives through it.
    // Only for us: the game opens it only in the folder of the project.
    class LevelEditor
    {
    public:
        // The camera begins at the point. What was done to the level before cannot be undone here.
        void Open(LevelLocation location, Gameplay::Level level, const glm::vec3& point);
        void Close() noexcept;

        // The file of the level was read again: the camera stays where it is.
        void SetLevel(Gameplay::Level level);

        [[nodiscard]] bool IsOpen() const noexcept;
        [[nodiscard]] bool IsEditing() const noexcept; // Open and not driving

        // Reads the keys and the mouse. Called once per frame, after Platform::DebugInterface::StartFrame().
        // The session must show the level of the editor.
        void Update(const Input::InputDevices& devices, float aspectRatio, float seconds, Gameplay::GameSession& session);

        // It has another name after it was renamed or copied.
        [[nodiscard]] const std::string& GetLevelName() const noexcept;

        // Another level should be loaded, or this one again. Only while the editor is open. If the level has changes, the
        // designer is asked first.
        void RequestLevel(std::string name);

        // The level to load, once after the designer has decided it.
        [[nodiscard]] std::optional<std::string> TakeChosenLevel() noexcept;

        // True once after the list of the levels has to be read again.
        [[nodiscard]] bool TakeCatalogChange() noexcept;

        // The level once after every change. The session has to be built again with it before the next Update().
        [[nodiscard]] std::optional<Gameplay::Level> TakeChangedLevel();

        // True once after everything that puts the level back to its start.
        [[nodiscard]] bool TakeRestart() noexcept;

        // Loads what the open tool needs, and shows what the brush for the ground has painted. Called once per frame after
        // Update(). After an error the game cannot go on.
        [[nodiscard]] std::expected<void, std::string> PrepareTool(Renderer::RenderSystem& renderSystem,
                                                                   Gameplay::GameSession& session,
                                                                   Platform::WindowSize pictureSize);

        // Shows the level as the editor sees it instead of the player, also the settings of the picture.
        void ChangeScene(const Gameplay::GameSession& session, Renderer::Scene& scene, float aspectRatio);

        // The bar and everything that lies over the level.
        void Draw(const Gameplay::LevelCatalog& catalog, float aspectRatio, Gameplay::GameSession& session);

    private:
        enum class Mode
        {
            Closed,
            Editing,
            Driving,
        };

        enum class Tool
        {
            Select,
            Place,
            Curve,
            Ground,
            Level,
        };

        void SwitchTo(Mode mode) noexcept;
        void SwitchTo(Tool tool) noexcept;
        void StartHistory(Gameplay::Level level);
        void MoveCamera(const Input::InputDevices& devices, float aspectRatio, float seconds);
        void DrawBar(float aspectRatio);
        void DrawTools();

        // Whatever they hold is given up. The selection stays.
        void StopTools() noexcept;

        // A tool is in the middle of a change that is not in the history yet.
        [[nodiscard]] bool IsToolBusy() const noexcept;
        void Undo();
        void Redo();
        void DrawPlayerView(const LevelPainter& painter, float aspectRatio) const;

        Mode m_mode = Mode::Closed;
        bool m_isRestartNeeded = false;
        bool m_isViewFast = true;
        LevelHistory m_history;
        Tool m_tool = Tool::Select;
        SelectTool m_selectTool;
        PlaceTool m_placeTool;
        CurveTool m_curveTool;
        GroundTool m_groundTool;
        LevelTool m_levelTool;
        RangeView m_rangeView;
        std::optional<CatalogPictures> m_catalogPictures; // Taken when they are needed for the first time
        bool m_arePicturesUsable = false;                 // Also the models of the level are there
        FileTool m_fileTool;
        EditorCamera m_camera;
        std::optional<glm::vec3> m_heldPoint; // The point of the ground that the mouse pulls

        Input::PressDetector m_undoPress;
        Input::PressDetector m_redoPress;
        Input::PressDetector m_drivePress;
        Input::PressDetector m_gameViewPress;
        Input::PressDetector m_wholeLevelPress;
        Input::PressDetector m_fastViewPress;
    };
}
