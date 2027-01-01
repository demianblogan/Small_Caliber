#include "Editor/LevelEditor.h"

#include "Gameplay/LevelBuilding.h"
#include "Input/Key.h"

#include <glm/vec2.hpp>
#include <imgui.h>
#include <imgui_internal.h> // For the bar below the one of the developer console

#include <array>
#include <cstddef>
#include <string>
#include <utility>

namespace SmallCaliber::Editor
{
    void LevelEditor::Open(LevelLocation location, Gameplay::Level level, const glm::vec3& point)
    {
        m_fileTool.Open(std::move(location), level);
        StartHistory(std::move(level));
        m_camera.Reset(point);
        m_heldPoint.reset();
        if (!IsOpen())
            SwitchTo(Mode::Editing);
    }

    void LevelEditor::Close() noexcept
    {
        SwitchTo(Mode::Closed);
    }

    void LevelEditor::SetLevel(Gameplay::Level level)
    {
        m_fileTool.Open(m_fileTool.GetLocation(), level);
        StartHistory(std::move(level));
    }

    void LevelEditor::StartHistory(Gameplay::Level level)
    {
        m_camera.SetLevelSize(Gameplay::CalculateLevelSize(level));
        m_history.Start(std::move(level));
        m_levelTool.ForgetProblems();
        m_selectTool.Reset();
        StopTools();
    }

    bool LevelEditor::IsOpen() const noexcept
    {
        return m_mode != Mode::Closed;
    }

    bool LevelEditor::IsEditing() const noexcept
    {
        return m_mode == Mode::Editing;
    }

    void LevelEditor::Update(const Input::InputDevices& devices, float aspectRatio, float seconds,
                             Gameplay::GameSession& session)
    {
        // Always, so that a key that is held while the editor opens does not count.
        const bool isDrivePressed = m_drivePress.Update(devices.keyboard.IsKeyHeld(Input::Key::F5));
        const bool isGameViewPressed = m_gameViewPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number1));
        const bool isWholeLevelPressed = m_wholeLevelPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number2));
        const bool isControlHeld =
            devices.keyboard.IsKeyHeld(Input::Key::LeftControl) || devices.keyboard.IsKeyHeld(Input::Key::RightControl);
        const bool isShiftHeld =
            devices.keyboard.IsKeyHeld(Input::Key::LeftShift) || devices.keyboard.IsKeyHeld(Input::Key::RightShift);
        const bool isUndoPressed = m_undoPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Z)) && isControlHeld;
        const bool isRedoPressed = m_redoPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Y)) && isControlHeld;
        const bool isFastViewPressed = m_fastViewPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number3));

        if (isDrivePressed && IsOpen() && !IsToolBusy() && !m_fileTool.IsAsking())
            SwitchTo(IsEditing() ? Mode::Driving : Mode::Editing);
        if (!IsEditing())
            return;

        m_fileTool.Update(devices, seconds, m_history.GetLevel(), IsToolBusy());
        if (m_fileTool.IsAsking())
            return;

        if (isGameViewPressed)
            m_camera.ShowGameView();
        if (isWholeLevelPressed)
            m_camera.ShowWholeLevel(aspectRatio);
        if (isFastViewPressed)
            m_isViewFast = !m_isViewFast;
        MoveCamera(devices, aspectRatio, seconds);
        if (!IsToolBusy() && (isRedoPressed || (isUndoPressed && isShiftHeld)))
        {
            Redo();
            return; // The level has to be built again before a tool looks at it
        }
        if (!IsToolBusy() && isUndoPressed)
        {
            Undo();
            return;
        }

        const Renderer::Camera camera = m_camera.GetCamera(aspectRatio);
        switch (m_tool)
        {
            case Tool::Select:
                m_selectTool.Update(devices, camera, aspectRatio, m_history, session);
                break;
            case Tool::Place:
                if (!m_placeTool.Update(devices, camera, aspectRatio, m_history))
                    SwitchTo(Tool::Select);
                break;
            case Tool::Curve:
                if (!m_curveTool.Update(devices, camera, aspectRatio, m_history))
                    SwitchTo(Tool::Select);
                break;
            case Tool::Ground:
                if (!m_groundTool.Update(devices, camera, aspectRatio, m_history, session))
                    SwitchTo(Tool::Select);
                break;
            case Tool::Level:
                if (!m_levelTool.Update(devices, camera, aspectRatio, m_history))
                    SwitchTo(Tool::Select);
                break;
        }
    }

    std::expected<void, std::string> LevelEditor::PrepareTool(Renderer::RenderSystem& renderSystem,
                                                              Gameplay::GameSession& session, Platform::WindowSize pictureSize)
    {
        m_arePicturesUsable = false;
        if (IsOpen())
            if (const auto shown = m_groundTool.ShowChange(m_history.GetLevel(), renderSystem, session); !shown.has_value())
                return shown;
        if (!IsEditing() || m_tool != Tool::Place)
            return {};

        if (const auto loaded = session.LoadAllModels(renderSystem); !loaded.has_value())
            return loaded;

        if (!m_catalogPictures.has_value())
        {
            const std::expected<CatalogPictures, std::string> pictures =
                CatalogPictures::Take(session, renderSystem, pictureSize);
            if (!pictures.has_value())
                return std::unexpected(pictures.error());

            m_catalogPictures = *pictures;
        }
        m_arePicturesUsable = true;

        return {};
    }

    std::optional<Gameplay::Level> LevelEditor::TakeChangedLevel()
    {
        if (std::optional<Gameplay::Level> level = m_fileTool.TakeNewLevel(); level.has_value())
        {
            // What was selected may not be there any more.
            m_selectTool.Reset();
            StopTools();
            m_history.Add(std::move(*level), {}, {});
        }
        if (!m_history.TakeChange())
            return std::nullopt;

        m_levelTool.ForgetProblems();
        m_camera.SetLevelSize(Gameplay::CalculateLevelSize(m_history.GetLevel()));
        m_fileTool.KeepChange(m_history.GetLevel());

        return m_history.GetLevel();
    }

    const std::string& LevelEditor::GetLevelName() const noexcept
    {
        return m_fileTool.GetLocation().name;
    }

    void LevelEditor::RequestLevel(std::string name)
    {
        m_fileTool.RequestLevel(std::move(name));
        if (m_fileTool.IsAsking() && !IsEditing())
            SwitchTo(Mode::Editing); // The question is seen only there
    }

    std::optional<std::string> LevelEditor::TakeChosenLevel() noexcept
    {
        return m_fileTool.TakeChosenLevel();
    }

    bool LevelEditor::TakeCatalogChange() noexcept
    {
        return m_fileTool.TakeCatalogChange();
    }

    bool LevelEditor::TakeRestart() noexcept
    {
        return std::exchange(m_isRestartNeeded, false);
    }

    void LevelEditor::ChangeScene(const Gameplay::GameSession& session, Renderer::Scene& scene, float aspectRatio)
    {
        scene.camera = m_camera.GetCamera(aspectRatio);
        scene.marks.clear(); // The aim of the player
        if (m_levelTool.GetNewLight().has_value())
            scene.light = *m_levelTool.GetNewLight();
        if (m_arePicturesUsable)
            m_placeTool.AddPreview(m_history.GetLevel(), session, scene);
        if (!m_isViewFast)
            return;

        scene.isGrassVolumetric = false;
        scene.lighting.areShadowsOn = false; // A third of the time of the video card
        scene.lighting.isOcclusionOn = false;
        scene.antiAliasing = Renderer::AntiAliasing::Off;
    }

    void LevelEditor::Draw(const Gameplay::LevelCatalog& catalog, float aspectRatio, Gameplay::GameSession& session)
    {
        if (IsEditing())
        {
            const Renderer::Camera camera = m_camera.GetCamera(aspectRatio);
            if (m_camera.IsFartherThanPlayer())
                DrawPlayerView(LevelPainter(camera, aspectRatio), aspectRatio);
            DrawBar(aspectRatio);
            DrawTools();
            m_rangeView.Draw(LevelPainter(camera, aspectRatio), m_selectTool.GetShownLevel(m_history),
                             m_levelTool.GetSenseConditions(m_history.GetLevel()), session.GetUsualRanges(),
                             m_selectTool.GetSelection());
            if (m_tool == Tool::Select)
                m_selectTool.Draw(camera, aspectRatio, m_history, session);
            else if (m_tool == Tool::Curve)
                m_curveTool.Draw(camera, aspectRatio, m_history);
            else if (m_tool == Tool::Ground)
                m_groundTool.Draw(camera, aspectRatio);
            else if (m_tool == Tool::Level)
            {
                m_levelTool.Draw(camera, aspectRatio, m_history);
                if (const std::optional<glm::vec2> place = m_levelTool.TakeShownPlace(); place.has_value())
                    m_camera.ShowPoint(glm::vec3(place->x, 0.0f, place->y));
            }
            else if (m_arePicturesUsable)
                m_placeTool.Draw(camera, aspectRatio, *m_catalogPictures);
            m_fileTool.Draw(catalog, m_history.GetLevel());
        }
        else if (IsOpen())
        {
            const ImVec2 corner = ImGui::GetMainViewport()->WorkPos;
            const float distance = ImGui::GetFontSize() * 0.5f;
            LevelPainter::DrawText(ImVec2(corner.x + distance, corner.y + distance), "F5: back to the editor");
        }
    }

    void LevelEditor::SwitchTo(Mode mode) noexcept
    {
        m_mode = mode;
        m_isRestartNeeded = true;
        m_heldPoint.reset();
        StopTools();
    }

    void LevelEditor::SwitchTo(Tool tool) noexcept
    {
        m_tool = tool;
        m_selectTool.Reset();
        StopTools();
    }

    void LevelEditor::StopTools() noexcept
    {
        m_placeTool.Stop();
        m_curveTool.Reset();
        m_groundTool.Reset();
        m_levelTool.Reset();
    }

    void LevelEditor::Undo()
    {
        StopTools();
        m_selectTool.Undo(m_history);
    }

    void LevelEditor::Redo()
    {
        StopTools();
        m_selectTool.Redo(m_history);
    }

    void LevelEditor::MoveCamera(const Input::InputDevices& devices, float aspectRatio, float seconds)
    {
        using Input::Key;

        const auto isHeld = [&devices](Key key, Key otherKey)
        { return devices.keyboard.IsKeyHeld(key) || devices.keyboard.IsKeyHeld(otherKey) ? 1.0f : 0.0f; };
        const bool isCommand = isHeld(Key::LeftControl, Key::RightControl) > 0.0f; // Ctrl+D does not mean to go right
        if (!isCommand)
            m_camera.Move(glm::vec2(isHeld(Key::D, Key::Right) - isHeld(Key::A, Key::Left),
                                    isHeld(Key::S, Key::Down) - isHeld(Key::W, Key::Up)),
                          seconds);

        const bool isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        const glm::vec2 mouse = FindMouse();
        const bool isWheelTaken =
            (m_tool == Tool::Place && m_placeTool.IsUsingWheel()) || (m_tool == Tool::Ground && GroundTool::IsUsingWheel());
        if (const float steps = ImGui::GetIO().MouseWheel; steps != 0.0f && isMouseOverLevel && !isWheelTaken)
            m_camera.Zoom(steps, mouse, aspectRatio);
        m_camera.Update(seconds);

        // Both buttons, because a touchpad has no middle one.
        constexpr std::array Buttons{ImGuiMouseButton_Middle, ImGuiMouseButton_Right};
        bool isDragging = false;
        for (const ImGuiMouseButton button : Buttons)
        {
            if (ImGui::IsMouseClicked(button) && isMouseOverLevel)
                m_heldPoint = Renderer::FindPointAtHeight(m_camera.GetCamera(aspectRatio), aspectRatio, mouse, 0.0f);
            isDragging = isDragging || ImGui::IsMouseDown(button);
        }
        if (!isDragging)
            m_heldPoint.reset();
        if (m_heldPoint.has_value() && ImGui::IsMousePosValid())
            m_camera.Drag(*m_heldPoint, mouse, aspectRatio);
    }

    void LevelEditor::DrawBar(float aspectRatio)
    {
        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;

        const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y * 2.0f;
        if (ImGui::BeginViewportSideBar("Editor Bar", ImGui::GetMainViewport(), ImGuiDir_Up, height, Flags))
        {
            if (ImGui::Button("Close"))
                Close();
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.CanUndo() || IsToolBusy());
            if (ImGui::Button("Undo"))
                Undo();
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.CanRedo() || IsToolBusy());
            if (ImGui::Button("Redo"))
                Redo();
            ImGui::EndDisabled();
            ImGui::SameLine();
            m_fileTool.DrawInBar(m_history.GetLevel(), IsToolBusy());

            // The other buttons stand at the right end.
            const std::array Labels{RangeView::GetBarLabel(), "Fast",      "Final", "Game Camera (1)",
                                    "Whole Level (2)",        "Drive (F5)"};
            const ImGuiStyle& style = ImGui::GetStyle();
            float width = style.ItemSpacing.x * static_cast<float>(Labels.size() - 1) + style.WindowPadding.x;
            for (const char* label : Labels)
                width += ImGui::CalcTextSize(label).x + style.FramePadding.x * 2.0f;
            ImGui::SameLine(ImGui::GetWindowWidth() - width);

            m_rangeView.DrawInBar();
            ImGui::SameLine();
            if (DrawChoice(Labels[1], m_isViewFast))
                m_isViewFast = true;
            ImGui::SetItemTooltip("Flat grass and no shadows, for building. Key 3 changes the view");
            ImGui::SameLine();
            if (DrawChoice(Labels[2], !m_isViewFast))
                m_isViewFast = false;
            ImGui::SetItemTooltip("As the player will see it. Key 3 changes the view");
            ImGui::SameLine();
            if (ImGui::Button(Labels[3]))
                m_camera.ShowGameView();
            ImGui::SameLine();
            if (ImGui::Button(Labels[4]))
                m_camera.ShowWholeLevel(aspectRatio);
            ImGui::SameLine();
            if (ImGui::Button(Labels[5]))
                SwitchTo(Mode::Driving);
        }
        ImGui::End();
    }

    void LevelEditor::DrawTools()
    {
        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing;

        const ImVec2 corner = ImGui::GetMainViewport()->WorkPos;
        const float distance = ImGui::GetFontSize() * 0.5f;
        ImGui::SetNextWindowPos(ImVec2(corner.x + distance, corner.y + distance));
        if (ImGui::Begin("Tools", nullptr, Flags))
        {
            ImGui::BeginDisabled(IsToolBusy());
            if (DrawChoice("Select ", m_tool == Tool::Select) && m_tool != Tool::Select)
                SwitchTo(Tool::Select);
            if (DrawChoice("Objects", m_tool == Tool::Place) && m_tool != Tool::Place)
                SwitchTo(Tool::Place);
            if (DrawChoice("Roads  ", m_tool == Tool::Curve) && m_tool != Tool::Curve)
                SwitchTo(Tool::Curve);
            ImGui::SetItemTooltip("Roads, brooks and rivers");
            if (DrawChoice("Ground ", m_tool == Tool::Ground) && m_tool != Tool::Ground)
                SwitchTo(Tool::Ground);
            ImGui::SetItemTooltip("Meadow, earth and sand");
            if (DrawChoice("Level  ", m_tool == Tool::Level) && m_tool != Tool::Level)
                SwitchTo(Tool::Level);
            ImGui::EndDisabled();
        }
        ImGui::End();
    }

    bool LevelEditor::IsToolBusy() const noexcept
    {
        return m_selectTool.IsChanging() || m_curveTool.IsChanging() || m_groundTool.IsChanging() || m_levelTool.IsChanging();
    }

    void LevelEditor::DrawPlayerView(const LevelPainter& painter, float aspectRatio) const
    {
        constexpr std::array Corners{glm::vec2(-1.0f, 1.0f), glm::vec2(1.0f, 1.0f), glm::vec2(1.0f, -1.0f),
                                     glm::vec2(-1.0f, -1.0f)};
        constexpr float Width = 0.12f;

        const Renderer::Camera playerCamera = m_camera.GetPlayerCamera(aspectRatio);
        std::array<glm::vec3, Corners.size()> points;
        for (std::size_t index = 0; index < Corners.size(); ++index)
            points[index] = Renderer::FindPointAtHeight(playerCamera, aspectRatio, Corners[index], 0.0f);

        painter.DrawOutline(points, IM_COL32_WHITE, Width);
        if (const std::optional<ImVec2> corner = painter.FindPlace(points[0]); corner.has_value())
            LevelPainter::DrawText(ImVec2(corner->x, corner->y - ImGui::GetFontSize() * 1.3f), "What the player sees");
    }
}
