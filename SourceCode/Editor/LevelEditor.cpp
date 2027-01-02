#include "Editor/LevelEditor.h"

#include "Editor/Inspector.h"
#include "Editor/PanelEdge.h"
#include "Editor/Tiles.h"
#include "Gameplay/LevelBuilding.h"
#include "Input/Key.h"
#include "Platform/InterfaceLook.h"

#include <glm/vec2.hpp>
#include <imgui.h>
#include <imgui_internal.h> // For the bar below the one of the developer console

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>
#include <utility>

namespace SmallCaliber::Editor
{
    namespace
    {
        // The background of the tabs, at the lower end of the window.
        void DrawTabBar(float height)
        {
            const ImVec2 corner = ImGui::GetWindowPos();
            const ImVec2 end(corner.x + ImGui::GetWindowWidth(), corner.y + ImGui::GetWindowHeight());
            const ImVec2 start(corner.x, end.y - height);
            ImGui::PushClipRect(corner, end, false);
            ImGui::GetWindowDrawList()->AddRectFilled(start, end, Platform::GetBarColor());
            ImGui::GetWindowDrawList()->AddLine(start, ImVec2(end.x, start.y), ImGui::GetColorU32(ImGuiCol_SeparatorHovered),
                                                ImGui::GetFontSize() * 0.1f);
            ImGui::PopClipRect();
        }

        // A button with a curved arrow, as everybody knows it from other editors.
        bool DrawArrowButton(const char* name, bool isToTheLeft)
        {
            constexpr float Radius = 0.3f; // All sizes are in heights of the button
            constexpr float TipSize = 0.19f;
            constexpr float LineWidth = 0.09f;
            constexpr float Pi = std::numbers::pi_v<float>;

            const float size = ImGui::GetFrameHeight();
            const ImVec2 corner = ImGui::GetCursorScreenPos();
            const bool isPressed = ImGui::Button(name, ImVec2(size * 1.3f, size));
            const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
            const ImVec2 middle(corner.x + size * 0.65f, corner.y + size * 0.56f);
            const float side = isToTheLeft ? -1.0f : 1.0f;

            // Over the top, from the tip to the other side and a little down.
            ImDrawList* drawList = ImGui::GetWindowDrawList();
            if (isToTheLeft)
                drawList->PathArcTo(middle, size * Radius, Pi, Pi * 2.25f);
            else
                drawList->PathArcTo(middle, size * Radius, Pi * 2.0f, Pi * 0.75f);
            drawList->PathStroke(color, size * LineWidth);

            const ImVec2 end(middle.x + side * size * Radius, middle.y);
            drawList->AddTriangleFilled(ImVec2(end.x - size * TipSize, end.y - size * 0.03f),
                                        ImVec2(end.x + size * TipSize, end.y - size * 0.03f),
                                        ImVec2(end.x, end.y + size * TipSize * 1.3f), color);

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
        m_levelTool.StartLevel();
        m_selectTool.Reset();
        StopTools();
    }

    bool LevelEditor::IsLevelChanged() const noexcept
    {
        return m_fileTool.IsLevelChanged();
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
        const bool isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Escape));
        const bool isFastViewPressed = m_fastViewPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Number3));

        const bool isUndoWanted = std::exchange(m_isUndoWanted, false);
        const bool isRedoWanted = std::exchange(m_isRedoWanted, false);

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
        if (!IsToolBusy() && (isRedoWanted || isRedoPressed || (isUndoPressed && isShiftHeld)))
        {
            Redo();
            return; // The level has to be built again before a tool looks at it
        }
        if (!IsToolBusy() && (isUndoWanted || isUndoPressed))
        {
            Undo();
            return;
        }

        const Renderer::Camera camera = m_camera.GetCamera(aspectRatio);
        const bool isSelectionBusy = m_selectTool.IsChanging();
        if (!isSelectionBusy && UpdateTool(devices, camera, aspectRatio, session))
        {
            m_selectTool.Rest();
            return;
        }

        const bool isAnythingSelected = !m_selectTool.GetSelection().empty();
        m_selectTool.Update(devices, camera, aspectRatio, m_history, session);

        // Who takes something on the level does not need the panel any more.
        const bool isPanelLeft = isCancelPressed && !isAnythingSelected && !isSelectionBusy;
        if (m_tool != Tool::None && (!m_selectTool.GetSelection().empty() || isPanelLeft))
        {
            m_tool = Tool::None;
            m_placeTool.Reset();
            m_groundTool.Reset();
            StopTools();
        }
    }

    bool LevelEditor::UpdateTool(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                                 Gameplay::GameSession& session)
    {
        switch (m_tool)
        {
            case Tool::None:
                break;
            case Tool::Place:
                return m_placeTool.Update(devices, camera, aspectRatio, m_history);
            case Tool::Curve:
                return m_curveTool.Update(devices, camera, aspectRatio, m_history);
            case Tool::Ground:
                return m_groundTool.Update(devices, camera, aspectRatio, m_history, session);
            case Tool::Level:
                return m_levelTool.Update(devices, camera, aspectRatio, m_history);
        }

        return false;
    }

    std::expected<void, std::string> LevelEditor::PrepareTool(Renderer::RenderSystem& renderSystem,
                                                              Gameplay::GameSession& session, Platform::WindowSize pictureSize)
    {
        m_arePicturesUsable = false;
        if (IsOpen())
            if (const auto shown = m_groundTool.ShowChange(m_history.GetLevel(), renderSystem, session); !shown.has_value())
                return shown;
        if (!IsEditing())
            return {};
        if ((m_tool == Tool::Curve || m_tool == Tool::Ground) && !m_groundPictures.has_value())
            m_groundPictures = GroundPictures::Load(renderSystem);
        if (m_tool != Tool::Place)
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
        if (const std::optional<Gameplay::LevelTexts> texts = m_fileTool.TakeNewTexts(); texts.has_value())
            m_history.ReplaceTexts(*texts);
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

    void LevelEditor::Draw(const Gameplay::LevelCatalog& catalog, float aspectRatio, Gameplay::GameSession& session,
                           UI::EditorSettings& settings)
    {
        if (IsEditing())
        {
            const Renderer::Camera camera = m_camera.GetCamera(aspectRatio);
            const World::LevelSize size = Gameplay::CalculateLevelSize(m_history.GetLevel());
            const auto margin = static_cast<float>(m_levelTool.GetLandMargin(m_history.GetLevel()));
            LevelPainter::HideOutside(camera, aspectRatio, glm::vec2(size.width, size.depth) + margin * 2.0f);
            if (m_camera.IsFartherThanPlayer())
                DrawPlayerView(LevelPainter(camera, aspectRatio), aspectRatio);

            // In this order, because every one of them leaves the room of the earlier ones free.
            DrawBar(aspectRatio);
            DrawTabs(settings);
            SetInspectorWidth(settings.inspectorWidth);
            m_rangeView.Draw(LevelPainter(camera, aspectRatio), m_selectTool.GetShownLevel(m_history),
                             m_levelTool.GetSenseConditions(m_history.GetLevel()), session.GetUsualRanges(),
                             m_selectTool.GetSelection());
            m_selectTool.Draw(camera, aspectRatio, m_history, session);
            DrawTool(camera, aspectRatio);
            settings.inspectorWidth = GetInspectorWidth();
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

    void LevelEditor::Open(Tool tool) noexcept
    {
        m_tool = tool;
        m_selectTool.Reset();
        m_placeTool.Reset();
        m_groundTool.Reset();
        StopTools();
    }

    void LevelEditor::StopTools() noexcept
    {
        m_placeTool.Stop();
        m_curveTool.Reset();
        m_groundTool.Stop();
        m_levelTool.Reset();
    }

    void LevelEditor::Undo()
    {
        StopTools();
        m_selectTool.Undo(m_history);
        if (m_tool != Tool::None)
            m_selectTool.Reset(); // The panel stays open
    }

    void LevelEditor::Redo()
    {
        StopTools();
        m_selectTool.Redo(m_history);
        if (m_tool != Tool::None)
            m_selectTool.Reset(); // The panel stays open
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
            (m_tool == Tool::Place && m_placeTool.IsUsingWheel()) || (m_tool == Tool::Ground && m_groundTool.IsUsingWheel());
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
        ImGui::PushStyleColor(ImGuiCol_WindowBg, Platform::GetBarColor());
        const bool isSeen = ImGui::BeginViewportSideBar("Editor Bar", ImGui::GetMainViewport(), ImGuiDir_Up, height, Flags);
        ImGui::PopStyleColor();
        if (isSeen)
        {
            DrawPanelShadow(ImGuiDir_Up);
            if (ImGui::Button("Close editor"))
                Close();
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.CanUndo() || IsToolBusy());
            if (DrawArrowButton("##Undo", true))
                m_isUndoWanted = true;
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("Undo (Ctrl+Z)");
            ImGui::SameLine();
            ImGui::BeginDisabled(!m_history.CanRedo() || IsToolBusy());
            if (DrawArrowButton("##Redo", false))
                m_isRedoWanted = true;
            ImGui::EndDisabled();
            ImGui::SetItemTooltip("Redo (Ctrl+Y)");
            ImGui::SameLine();
            m_fileTool.DrawInBar(m_history.GetLevel(), IsToolBusy());

            // The other buttons stand at the right end.
            const std::array Labels{RangeView::GetBarLabel(), "View", "Test drive (F5)"};
            const ImGuiStyle& style = ImGui::GetStyle();
            float width = style.ItemSpacing.x * static_cast<float>(Labels.size() - 1) + style.WindowPadding.x;
            for (const char* label : Labels)
                width += ImGui::CalcTextSize(label).x + style.FramePadding.x * 2.0f;
            ImGui::SameLine(ImGui::GetWindowWidth() - width);

            m_rangeView.DrawInBar();
            ImGui::SameLine();
            DrawViewMenu(aspectRatio);
            ImGui::SameLine();
            if (ImGui::Button(Labels[2]))
                SwitchTo(Mode::Driving);
            ImGui::SetItemTooltip("Play the level as it is now. F5 leads back to the editor");
        }
        ImGui::End();
    }

    void LevelEditor::DrawViewMenu(float aspectRatio)
    {
        constexpr const char* MenuName = "View of the level";

        if (ImGui::Button("View"))
            ImGui::OpenPopup(MenuName);
        if (!ImGui::BeginPopup(MenuName))
            return;

        ImGui::SeparatorText("Camera");
        if (ImGui::MenuItem("As near as in the game", "1"))
            m_camera.ShowGameView();
        if (ImGui::MenuItem("Whole level", "2"))
            m_camera.ShowWholeLevel(aspectRatio);

        ImGui::SeparatorText("Scene graphics (3)");
        if (ImGui::RadioButton("Low: flat grass, no shadows, fast", m_isViewFast))
            m_isViewFast = true;
        if (ImGui::RadioButton("High: as the player sees it", !m_isViewFast))
            m_isViewFast = false;
        ImGui::EndPopup();
    }

    void LevelEditor::DrawTabs(UI::EditorSettings& settings)
    {
        struct Tab
        {
            const char* name;
            Tool tool;
        };

        constexpr std::array Tabs{Tab{"Objects", Tool::Place}, Tab{"Roads and water", Tool::Curve},
                                  Tab{"Ground", Tool::Ground}, Tab{"Level settings", Tool::Level}};
        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings;

        // In a smaller window the level should still be seen above the panel.
        constexpr float MaxShare = 0.6f;

        const float spacing = ImGui::GetStyle().ItemSpacing.y;
        const float rowHeight = ImGui::GetFrameHeight();
        const float unit = ImGui::GetFontSize() / 100.0f;
        const bool hasTiles = m_tool == Tool::Place || m_tool == Tool::Curve || m_tool == Tool::Ground;
        const float minTilesHeight = unit * UI::EditorSettings::MinCatalogHeight;
        const float maxTilesHeight = std::max(ImGui::GetMainViewport()->Size.y * MaxShare, minTilesHeight);
        float tilesHeight = m_tool == Tool::Place ? m_placeTool.CalculateThingsHeight() : CalculateTilesHeight(1);
        if (settings.catalogHeight > 0)
            tilesHeight = unit * static_cast<float>(settings.catalogHeight);
        tilesHeight = std::clamp(tilesHeight, minTilesHeight, maxTilesHeight);

        // The tabs are always there and have a bar of their own. The groups of the things above them belong to the tiles, and
        // without a border in between the tabs would look like more groups.
        const float margin = ImGui::GetStyle().WindowPadding.y;
        const float barHeight = rowHeight + margin * 2.0f;
        float height = barHeight;
        if (m_tool == Tool::Place)
            height += spacing + rowHeight;
        if (hasTiles)
            height += margin * 2.0f + tilesHeight;
        height = std::ceil(height); // Otherwise a line of the level is seen below the panel
        if (ImGui::BeginViewportSideBar("Editor Tabs", ImGui::GetMainViewport(), ImGuiDir_Down, height, Flags))
        {
            DrawPanelShadow(ImGuiDir_Down);
            if (hasTiles)
            {
                float shownHeight = tilesHeight;
                if (const PanelPull pull = DrawPanelEdge(ImGuiDir_Down, shownHeight, minTilesHeight, maxTilesHeight);
                    pull.isReset)
                    settings.catalogHeight = 0;
                else if (pull.isChanged)
                    settings.catalogHeight =
                        std::min(static_cast<int>(std::lround(shownHeight / unit)), UI::EditorSettings::MaxCatalogHeight);
            }

            if (m_tool == Tool::Place && m_arePicturesUsable)
                m_placeTool.DrawCatalog(*m_catalogPictures, tilesHeight);
            else if (m_tool == Tool::Curve && m_groundPictures.has_value())
                m_curveTool.DrawTiles(*m_groundPictures, tilesHeight);
            else if (m_tool == Tool::Ground && m_groundPictures.has_value())
                m_groundTool.DrawTiles(*m_groundPictures, tilesHeight);

            DrawTabBar(barHeight);

            // The tabs are always at the edge of the screen, so they stay under the mouse when a panel opens.
            ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - ImGui::GetFrameHeight());
            ImGui::BeginDisabled(IsToolBusy());
            for (const Tab& tab : Tabs)
            {
                if (tab.tool != Tabs.front().tool)
                    ImGui::SameLine();
                if (DrawChoice(tab.name, m_tool == tab.tool))
                    Open(m_tool == tab.tool ? Tool::None : tab.tool);
            }
            ImGui::EndDisabled();
        }
        ImGui::End();
    }

    void LevelEditor::DrawTool(const Renderer::Camera& camera, float aspectRatio)
    {
        switch (m_tool)
        {
            case Tool::None:
                break;
            case Tool::Place:
                if (m_arePicturesUsable)
                    m_placeTool.Draw(camera, aspectRatio, m_history.GetLevel());
                break;
            case Tool::Curve:
                m_curveTool.Draw(camera, aspectRatio, m_history);
                break;
            case Tool::Ground:
                m_groundTool.Draw(camera, aspectRatio);
                break;
            case Tool::Level:
                m_levelTool.Draw(camera, aspectRatio, m_history);
                if (const std::optional<glm::vec2> place = m_levelTool.TakeShownPlace(); place.has_value())
                    m_camera.ShowPoint(glm::vec3(place->x, 0.0f, place->y));
                break;
        }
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
