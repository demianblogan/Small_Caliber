#include "Editor/LevelEditor.h"

#include "Input/Key.h"

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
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
        // Where the mouse is in the picture, see EditorCamera.
        glm::vec2 FindMouse()
        {
            const ImVec2 position = ImGui::GetIO().MousePos;
            const ImVec2 size = ImGui::GetIO().DisplaySize;
            if (!ImGui::IsMousePosValid() || size.x <= 0.0f || size.y <= 0.0f)
                return glm::vec2(0.0f);

            return glm::vec2(position.x / size.x * 2.0f - 1.0f, 1.0f - position.y / size.y * 2.0f);
        }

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

        // White with a dark edge, readable on everything. Lies over the level and under all windows.
        void DrawTextOnLevel(ImVec2 position, const char* text)
        {
            ImDrawList* drawList = ImGui::GetBackgroundDrawList();
            for (const float x : {-1.0f, 1.0f})
                for (const float y : {-1.0f, 1.0f})
                    drawList->AddText(ImVec2(position.x + x, position.y + y), IM_COL32_BLACK, text);
            drawList->AddText(position, IM_COL32_WHITE, text);
        }
    }

    void LevelEditor::Open(World::LevelSize size, const glm::vec3& point)
    {
        m_camera.SetLevelSize(size);
        m_camera.Reset(point);
        m_heldPoint.reset();
        if (!IsOpen())
            SwitchTo(Mode::Editing);
    }

    void LevelEditor::Close() noexcept
    {
        SwitchTo(Mode::Closed);
    }

    void LevelEditor::SetLevelSize(World::LevelSize size) noexcept
    {
        m_camera.SetLevelSize(size);
    }

    bool LevelEditor::IsOpen() const noexcept
    {
        return m_mode != Mode::Closed;
    }

    bool LevelEditor::IsEditing() const noexcept
    {
        return m_mode == Mode::Editing;
    }

    void LevelEditor::Update(const Input::InputDevices& devices, float aspectRatio, float seconds)
    {
        // Always, so that a key that is held while the editor opens does not count.
        const bool isDrivePressed = m_drivePress.Update(devices.keyboard.IsKeyHeld(Input::Key::F5));
        const bool isGameViewPressed = m_gameViewPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number1));
        const bool isWholeLevelPressed = m_wholeLevelPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number2));
        const bool isFastViewPressed = m_fastViewPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number3));

        if (isDrivePressed && IsOpen())
            SwitchTo(IsEditing() ? Mode::Driving : Mode::Editing);
        if (!IsEditing())
            return;

        if (isGameViewPressed)
            m_camera.ShowGameView();
        if (isWholeLevelPressed)
            m_camera.ShowWholeLevel(aspectRatio);
        if (isFastViewPressed)
            m_isViewFast = !m_isViewFast;
        MoveCamera(devices, aspectRatio, seconds);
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

    void LevelEditor::Draw(std::string_view levelName, float aspectRatio)
    {
        if (IsEditing())
        {
            if (m_camera.IsFartherThanPlayer())
                DrawPlayerView(aspectRatio);
            DrawBar(levelName, aspectRatio);
        }
        else if (IsOpen())
        {
            const ImVec2 corner = ImGui::GetMainViewport()->WorkPos;
            const float distance = ImGui::GetFontSize() * 0.5f;
            DrawTextOnLevel(ImVec2(corner.x + distance, corner.y + distance), "F5: back to the editor");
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

    void LevelEditor::DrawBar(std::string_view levelName, float aspectRatio)
    {
        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;

        const float height = ImGui::GetFrameHeight() + ImGui::GetStyle().WindowPadding.y * 2.0f;
        if (ImGui::BeginViewportSideBar("Editor Bar", ImGui::GetMainViewport(), ImGuiDir_Up, height, Flags))
        {
            if (ImGui::Button("Close"))
                Close();
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(levelName.data(), levelName.data() + levelName.size());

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

    void LevelEditor::DrawPlayerView(float aspectRatio) const
    {
        constexpr std::array Corners{glm::vec2(-1.0f, 1.0f), glm::vec2(1.0f, 1.0f), glm::vec2(1.0f, -1.0f),
                                     glm::vec2(-1.0f, -1.0f)};
        constexpr float Thickness = 0.12f; // Of a line, in heights of the text

        const Renderer::Camera playerCamera = m_camera.GetPlayerCamera(aspectRatio);
        const glm::mat4 toPicture = Renderer::CalculateViewProjection(m_camera.GetCamera(aspectRatio), aspectRatio);
        const ImVec2 size = ImGui::GetIO().DisplaySize;

        std::array<ImVec2, Corners.size()> points;
        for (std::size_t index = 0; index < Corners.size(); ++index)
        {
            const glm::vec3 onGround = Renderer::FindPointAtHeight(playerCamera, aspectRatio, Corners[index], 0.0f);
            const glm::vec4 place = toPicture * glm::vec4(onGround, 1.0f);
            points[index] = ImVec2((place.x / place.w + 1.0f) * 0.5f * size.x, (1.0f - place.y / place.w) * 0.5f * size.y);
        }

        const float fontSize = ImGui::GetFontSize();
        ImGui::GetBackgroundDrawList()->AddPolyline(points.data(), static_cast<int>(points.size()), IM_COL32_WHITE,
                                                    ImDrawFlags_Closed, fontSize * Thickness);
        DrawTextOnLevel(ImVec2(points[0].x, points[0].y - fontSize * 1.3f), "What the player sees");
    }
}
