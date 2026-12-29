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
    namespace
    {
        // Green as long as it is chosen.
        bool DrawChoice(const char* label, bool isChosen)
        {
            if (isChosen)
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            const bool isPressed = ImGui::Button(label);
            if (isChosen)
                ImGui::PopStyleColor();

            return isPressed;
        }
    }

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
        m_selectTool.Reset();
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
        const bool isFastViewPressed = m_fastViewPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number3));

        if (isDrivePressed && IsOpen() && !m_selectTool.IsChanging() && !m_fileTool.IsAsking())
            SwitchTo(IsEditing() ? Mode::Driving : Mode::Editing);
        if (!IsEditing())
            return;

        m_fileTool.Update(devices, seconds, m_history.GetLevel(), m_selectTool.IsChanging());
        if (m_fileTool.IsAsking())
            return;

        if (isGameViewPressed)
            m_camera.ShowGameView();
        if (isWholeLevelPressed)
            m_camera.ShowWholeLevel(aspectRatio);
        if (isFastViewPressed)
            m_isViewFast = !m_isViewFast;
        MoveCamera(devices, aspectRatio, seconds);
        m_selectTool.Update(devices, m_camera.GetCamera(aspectRatio), aspectRatio, m_history, session);
    }

    std::optional<Gameplay::Level> LevelEditor::TakeChangedLevel()
    {
        if (std::optional<Gameplay::Level> level = m_fileTool.TakeNewLevel(); level.has_value())
        {
            // What was selected may not be there any more.
            m_selectTool.Reset();
            m_history.Add(std::move(*level), {}, {});
        }
        if (!m_history.TakeChange())
            return std::nullopt;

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

    void LevelEditor::ChangeScene(Renderer::Scene& scene, float aspectRatio) const
    {
        scene.camera = m_camera.GetCamera(aspectRatio);
        scene.marks.clear(); // The aim of the player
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
            m_selectTool.Draw(camera, aspectRatio, m_history, session);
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
        if (const float steps = ImGui::GetIO().MouseWheel; steps != 0.0f && isMouseOverLevel)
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
            ImGui::BeginDisabled(!m_history.CanUndo() || m_selectTool.IsChanging());
            if (ImGui::Button("Undo"))
                m_selectTool.Undo(m_history);
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.CanRedo() || m_selectTool.IsChanging());
            if (ImGui::Button("Redo"))
                m_selectTool.Redo(m_history);
            ImGui::EndDisabled();
            ImGui::SameLine();
            m_fileTool.DrawInBar(m_history.GetLevel(), m_selectTool.IsChanging());

            // The other buttons stand at the right end.
            constexpr std::array Labels{"Fast", "Final", "Game Camera (1)", "Whole Level (2)", "Drive (F5)"};
            const ImGuiStyle& style = ImGui::GetStyle();
            float width = style.ItemSpacing.x * static_cast<float>(Labels.size() - 1) + style.WindowPadding.x;
            for (const char* label : Labels)
                width += ImGui::CalcTextSize(label).x + style.FramePadding.x * 2.0f;
            ImGui::SameLine(ImGui::GetWindowWidth() - width);

            if (DrawChoice(Labels[0], m_isViewFast))
                m_isViewFast = true;
            ImGui::SetItemTooltip("Flat grass and no shadows, for building. Key 3 changes the view");
            ImGui::SameLine();
            if (DrawChoice(Labels[1], !m_isViewFast))
                m_isViewFast = false;
            ImGui::SetItemTooltip("As the player will see it. Key 3 changes the view");
            ImGui::SameLine();
            if (ImGui::Button(Labels[2]))
                m_camera.ShowGameView();
            ImGui::SameLine();
            if (ImGui::Button(Labels[3]))
                m_camera.ShowWholeLevel(aspectRatio);
            ImGui::SameLine();
            if (ImGui::Button(Labels[4]))
                SwitchTo(Mode::Driving);
        }
        ImGui::End();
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
