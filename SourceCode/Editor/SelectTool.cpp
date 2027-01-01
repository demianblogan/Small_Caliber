#include "Editor/SelectTool.h"

#include "Core/Math/Angle.h"
#include "Editor/GroveChanges.h"
#include "Editor/LevelChanges.h"
#include "Editor/RangeView.h"
#include "Input/Key.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <string>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;

    namespace
    {
        constexpr ImU32 SelectedColor = IM_COL32(93, 255, 159, 255);
        constexpr ImU32 HoveredColor = IM_COL32(255, 255, 255, 160);
        constexpr ImU32 RingColor = IM_COL32(255, 211, 77, 255);

        // In heights of the text.
        constexpr float LineWidth = 0.14f;
        constexpr float HandleSize = 0.45f;

        // On the ring, along X and Z: at the lower right.
        constexpr glm::vec2 HandleDirection(0.7071f, 0.7071f);

        bool IsMouseOnRing(const LevelPainter& painter, glm::vec2 middle, float radius, glm::vec2 mouseOnGround)
        {
            const glm::vec2 way = mouseOnGround - middle;
            const float length = glm::length(way);
            if (length < 0.001f)
                return false;

            const glm::vec2 nearest = middle + way / length * radius;

            return painter.IsMouseAt(glm::vec3(nearest.x, 0.0f, nearest.y));
        }

        glm::vec3 FindHandle(glm::vec2 middle, float radius)
        {
            return PutOnGround(middle + HandleDirection * radius);
        }

        // Counter-clockwise from above, 0 leads to the right.
        float CalculateAngleInDegrees(glm::vec2 way)
        {
            return glm::degrees(std::atan2(-way.y, way.x));
        }
    }

    void SelectTool::Reset() noexcept
    {
        m_selection.clear();
        m_hovered.reset();
        m_action = Action::None;
        m_isTurningByKey = false;
        m_changedLevel.reset();
        m_routeTool.Reset();
    }

    void SelectTool::Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                            LevelHistory& history, Gameplay::GameSession& session)
    {
        using Input::Key;

        const bool isShiftHeld = devices.keyboard.IsKeyHeld(Key::LeftShift) || devices.keyboard.IsKeyHeld(Key::RightShift);
        const LevelPainter painter(camera, aspectRatio);
        if (ImGui::IsMousePosValid())
            m_mouseOnGround = FindMouseOnGround(camera, aspectRatio);

        const std::optional<std::size_t> enemy = FindOnlyEnemy();
        const bool isRouteBusy = m_action == Action::None && !m_changedLevel.has_value() &&
                                 m_routeTool.Update(devices, painter, m_mouseOnGround, enemy, history);
        UseKeys(devices, isRouteBusy, history, session);
        if (isRouteBusy)
        {
            m_hovered.reset();
            return;
        }

        if (m_action != Action::None)
        {
            const bool isHeld =
                m_isTurningByKey ? devices.keyboard.IsKeyHeld(Key::R) : ImGui::IsMouseDown(ImGuiMouseButton_Left);
            if (isHeld)
                Continue(isShiftHeld, history, session);
            else
                Finish(painter, isShiftHeld, history);

            return;
        }

        m_hovered.reset();
        if (ImGui::GetIO().WantCaptureMouse || !ImGui::IsMousePosValid() || m_changedLevel.has_value())
            return;

        m_hovered =
            session.FindItemOnRay(camera.position, glm::vec3(m_mouseOnGround.x, 0.0f, m_mouseOnGround.y) - camera.position);
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            PressButton(painter, isShiftHeld, history, session);
    }

    bool SelectTool::IsChanging() const noexcept
    {
        return m_action != Action::None || m_changedLevel.has_value() || m_routeTool.IsChanging();
    }

    void SelectTool::Undo(LevelHistory& history)
    {
        if (history.CanUndo())
            m_selection = history.Undo();
    }

    void SelectTool::Redo(LevelHistory& history)
    {
        if (history.CanRedo())
            m_selection = history.Redo();
    }

    void SelectTool::Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history,
                          Gameplay::GameSession& session)
    {
        const LevelPainter painter(camera, aspectRatio);
        DrawMarks(painter, history, session);
        m_routeTool.Draw(painter, GetShownLevel(history), session);
        if (!m_selection.empty())
            DrawWindow(history, session);

        const char* const routeHint = m_routeTool.GetHint();
        LevelPainter::DrawHint(
            routeHint != nullptr ? routeHint
            : m_selection.empty()
                ? "Click: select   Drag: select with a frame   Shift: add   Right button: move the view   Wheel: zoom"
                : "Drag: move   R or the ring: turn, with Shift by 15 degrees   Ctrl+D: copy   Del: delete   Ctrl+Z: undo");
    }

    const Selection& SelectTool::GetSelection() const noexcept
    {
        return m_selection;
    }

    const Level& SelectTool::GetShownLevel(const LevelHistory& history) const
    {
        return m_changedLevel.has_value() ? *m_changedLevel : history.GetLevel();
    }

    std::optional<std::size_t> SelectTool::FindOnlyEnemy() const
    {
        if (m_selection.size() != 1 || m_selection.front().kind != LevelItem::Kind::Enemy)
            return std::nullopt;

        return m_selection.front().index;
    }

    bool SelectTool::IsSelected(const LevelItem& item) const
    {
        return std::ranges::contains(m_selection, item);
    }

    bool SelectTool::IsAnyGrowing(const Level& level) const
    {
        return std::ranges::any_of(m_selection, [&level](const LevelItem& item) { return CanGrow(level, item); });
    }

    std::vector<std::vector<glm::vec3>> SelectTool::FindOutlines(const Level& level, const LevelItem& item,
                                                                 const Gameplay::GameSession& session)
    {
        if (item.kind == LevelItem::Kind::Grove)
        {
            const Gameplay::Grove& grove = level.groves[item.index];

            return {CreateEllipse(grove.place, grove.radii, glm::radians(grove.headingInDegrees))};
        }

        if (item.kind == LevelItem::Kind::Fence)
        {
            constexpr float HalfWidth = 0.3f;

            const Gameplay::FenceRow& fence = level.fences[item.index];
            const float length = static_cast<float>(fence.sectionCount) * Gameplay::FenceSectionLength;
            std::vector<glm::vec3> corners;
            for (const glm::vec2 corner : {glm::vec2(-HalfWidth, -HalfWidth), glm::vec2(length + HalfWidth, -HalfWidth),
                                           glm::vec2(length + HalfWidth, HalfWidth), glm::vec2(-HalfWidth, HalfWidth)})
            {
                const glm::vec2 way = Core::TurnOnGround(corner, glm::radians(fence.headingInDegrees));
                corners.emplace_back(fence.x + way.x, 0.0f, fence.z + way.y);
            }

            return {std::move(corners)};
        }

        std::vector<std::vector<glm::vec3>> outlines;
        for (const std::array<glm::vec3, 4>& corners : session.FindItemOutlines(item))
            outlines.emplace_back(corners.begin(), corners.end());

        return outlines;
    }

    std::optional<SelectTool::Ring> SelectTool::FindRing(const Level& level, const Gameplay::GameSession& session) const
    {
        constexpr float Room = 0.5f; // In meters, between the things and the ring
        constexpr float MinRadius = 1.5f;

        if (m_selection.empty())
            return std::nullopt;

        Ring ring{.middle = FindMiddle(level, m_selection), .radius = MinRadius};
        for (const LevelItem& item : m_selection)
            for (const std::vector<glm::vec3>& outline : FindOutlines(level, item, session))
                for (const glm::vec3& point : outline)
                    ring.radius = std::max(ring.radius, glm::distance(ring.middle, glm::vec2(point.x, point.z)) + Room);

        return ring;
    }

    void SelectTool::UseKeys(const Input::InputDevices& devices, bool areTaken, LevelHistory& history,
                             Gameplay::GameSession& session)
    {
        using Input::Key;

        // All of them always, so that a key that was held before does not count.
        const auto isHeld = [&devices](Key key) { return devices.keyboard.IsKeyHeld(key); };
        const bool isControlHeld = isHeld(Key::LeftControl) || isHeld(Key::RightControl);
        const bool isCopyPressed = m_copyPress.Update(isHeld(Key::D)) && isControlHeld;
        const bool isDeletePressed = m_deletePress.Update(isHeld(Key::Delete));
        const bool isCancelPressed = m_cancelPress.Update(isHeld(Key::Escape));
        const bool isTurnPressed = m_turnPress.Update(isHeld(Key::R)) && !isControlHeld;

        if (areTaken)
            return;
        if (IsChanging())
        {
            if (isCancelPressed && m_action != Action::None)
                Cancel(history, session);
            return;
        }

        if (isCancelPressed)
            m_selection.clear();
        else if (isCopyPressed)
            Copy(history);
        else if (isDeletePressed)
            Delete(history);
        else if (isTurnPressed && !m_selection.empty())
        {
            StartAction(Action::Turning, history.GetLevel());
            m_isTurningByKey = true;
        }
    }

    void SelectTool::PressButton(const LevelPainter& painter, bool isAdding, const LevelHistory& history,
                                 const Gameplay::GameSession& session)
    {
        const Level& level = history.GetLevel();
        if (const std::optional<Ring> ring = FindRing(level, session); ring.has_value())
        {
            if (IsAnyGrowing(level) && painter.IsMouseAt(FindHandle(ring->middle, ring->radius)))
            {
                StartAction(Action::Growing, level);
                return;
            }
            if (IsMouseOnRing(painter, ring->middle, ring->radius, m_mouseOnGround))
            {
                StartAction(Action::Turning, level);
                return;
            }
        }

        if (!m_hovered.has_value())
        {
            StartAction(Action::Framing, level);
            return;
        }

        if (isAdding && IsSelected(*m_hovered))
        {
            std::erase(m_selection, *m_hovered);
            return;
        }

        if (!IsSelected(*m_hovered))
        {
            if (!isAdding)
                m_selection.clear();
            m_selection.push_back(*m_hovered);
        }
        StartAction(Action::Pressing, level);
    }

    void SelectTool::Continue(bool isShiftHeld, const LevelHistory& history, Gameplay::GameSession& session)
    {
        constexpr float SnapInDegrees = 15.0f;
        constexpr float MinDistance = 0.1f; // From the middle, in meters

        const Level& level = history.GetLevel();
        if (m_action == Action::Pressing && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            m_action = Action::Moving;

        ItemChange change{.middle = m_middle};
        switch (m_action)
        {
            case Action::None:
            case Action::Pressing:
                return;
            case Action::Framing:
            {
                ImDrawList* drawList = ImGui::GetBackgroundDrawList();
                drawList->AddRectFilled(m_startOnScreen, ImGui::GetIO().MousePos, IM_COL32(93, 255, 159, 40));
                drawList->AddRect(m_startOnScreen, ImGui::GetIO().MousePos, SelectedColor);
                return;
            }
            case Action::Moving:
                change.shift = m_mouseOnGround - m_startOnGround;
                break;
            case Action::Turning:
            {
                change.turnInDegrees =
                    CalculateAngleInDegrees(m_mouseOnGround - m_middle) - CalculateAngleInDegrees(m_startOnGround - m_middle);
                if (!isShiftHeld)
                    break;

                // A single thing gets a round angle itself, several ones turn by a round angle.
                const float before =
                    m_selection.size() == 1 ? Gameplay::GetItemPlace(level, m_selection.front()).headingInDegrees : 0.0f;
                change.turnInDegrees = std::round((before + change.turnInDegrees) / SnapInDegrees) * SnapInDegrees - before;
                break;
            }
            case Action::Growing:
                change.growth = std::max(glm::distance(m_mouseOnGround, m_middle), MinDistance) /
                                std::max(glm::distance(m_startOnGround, m_middle), MinDistance);
                break;
        }
        Show(ChangeItems(level, m_selection, change), history, session);
    }

    void SelectTool::Finish(const LevelPainter& painter, bool isAdding, LevelHistory& history)
    {
        if (m_action == Action::Framing)
            SelectInFrame(painter, isAdding, history.GetLevel());
        else if (m_action == Action::Pressing && !isAdding && m_hovered.has_value())
            m_selection = {*m_hovered}; // A click on one of several chooses this one

        m_action = Action::None;
        m_isTurningByKey = false;
        if (m_changedLevel.has_value())
            Commit(history);
    }

    void SelectTool::StartAction(Action action, const Level& level)
    {
        m_action = action;
        m_isTurningByKey = false;
        m_startOnGround = m_mouseOnGround;
        m_startOnScreen = ImGui::GetIO().MousePos;
        if (!m_selection.empty())
            m_middle = FindMiddle(level, m_selection);
    }

    void SelectTool::SelectInFrame(const LevelPainter& painter, bool isAdding, const Level& level)
    {
        if (!isAdding)
            m_selection.clear();
        if (!ImGui::IsMousePosValid())
            return;

        const ImVec2 mouse = ImGui::GetIO().MousePos;
        const ImVec2 lowest(std::min(m_startOnScreen.x, mouse.x), std::min(m_startOnScreen.y, mouse.y));
        const ImVec2 highest(std::max(m_startOnScreen.x, mouse.x), std::max(m_startOnScreen.y, mouse.y));
        for (const LevelItem& item : CollectItems(level))
        {
            const glm::vec2 middle = FindItemMiddle(level, item);
            const std::optional<ImVec2> place = painter.FindPlace(glm::vec3(middle.x, 0.0f, middle.y));
            if (place.has_value() && place->x > lowest.x && place->x < highest.x && place->y > lowest.y &&
                place->y < highest.y && !IsSelected(item))
                m_selection.push_back(item);
        }
    }

    void SelectTool::Show(Level level, const LevelHistory& history, Gameplay::GameSession& session)
    {
        for (const LevelItem& item : m_selection)
            session.ShowItemAt(item, Gameplay::GetItemPlace(history.GetLevel(), item), Gameplay::GetItemPlace(level, item));
        m_changedLevel = std::move(level);
    }

    void SelectTool::Cancel(const LevelHistory& history, Gameplay::GameSession& session)
    {
        Show(history.GetLevel(), history, session);
        m_changedLevel.reset();
        m_action = Action::None;
        m_isTurningByKey = false;
    }

    void SelectTool::Commit(LevelHistory& history)
    {
        history.Add(std::move(*m_changedLevel), m_selection, m_selection);
        m_changedLevel.reset();
    }

    void SelectTool::Copy(LevelHistory& history)
    {
        constexpr glm::vec2 Shift(1.5f, 1.5f); // In meters: the copy is seen at once

        CopiedItems copied = CopyItems(history.GetLevel(), m_selection, Shift);
        if (copied.copies.empty())
            return;

        history.Add(std::move(copied.level), m_selection, copied.copies);
        m_selection = std::move(copied.copies);
    }

    void SelectTool::Delete(LevelHistory& history)
    {
        const bool isOnlyPlayer =
            std::ranges::all_of(m_selection, [](const LevelItem& item) { return item.kind == LevelItem::Kind::Player; });
        if (isOnlyPlayer) // Or nothing at all
            return;

        history.Add(DeleteItems(history.GetLevel(), m_selection), m_selection, {});
        m_selection.clear();
    }

    void SelectTool::TakeApart(LevelHistory& history, const Gameplay::GameSession& session)
    {
        CopiedItems parts = TakeGrovesApart(history.GetLevel(), m_selection, session.GetGround());
        history.Add(std::move(parts.level), m_selection, parts.copies);
        m_selection = std::move(parts.copies);
    }

    void SelectTool::DrawMarks(const LevelPainter& painter, const LevelHistory& history,
                               const Gameplay::GameSession& session) const
    {
        const Level& level = GetShownLevel(history);
        const auto draw = [&](const LevelItem& item, ImU32 color)
        {
            for (const std::vector<glm::vec3>& outline : FindOutlines(level, item, session))
                painter.DrawOutline(outline, color, LineWidth);
        };

        if (m_hovered.has_value() && m_action == Action::None && !IsSelected(*m_hovered))
            draw(*m_hovered, HoveredColor);
        for (const LevelItem& item : m_selection)
            draw(item, SelectedColor);

        const std::optional<Ring> ring = FindRing(level, session);
        if (!ring.has_value())
            return;

        painter.DrawOutline(CreateEllipse(ring->middle, glm::vec2(ring->radius), 0.0f), RingColor, LineWidth);
        const std::optional<ImVec2> handle = painter.FindPlace(FindHandle(ring->middle, ring->radius));
        if (handle.has_value() && IsAnyGrowing(level))
        {
            const float size = ImGui::GetFontSize() * HandleSize;
            ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(handle->x - size, handle->y - size),
                                                          ImVec2(handle->x + size, handle->y + size), RingColor);
        }
    }

    void SelectTool::DrawWindow(LevelHistory& history, Gameplay::GameSession& session)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - fontSize, viewport->WorkPos.y + fontSize),
                                ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(fontSize * 20.0f, 0.0f));
        if (ImGui::Begin("Selection", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse))
        {
            Level level = GetShownLevel(history);
            if (m_selection.size() == 1)
            {
                const std::string_view name = GetItemName(level, m_selection.front());
                ImGui::TextUnformatted(name.data(), name.data() + name.size());
                // The mouse on the level may change the same numbers at this moment.
                ImGui::BeginDisabled(m_action != Action::None || m_routeTool.IsChanging());
                if (DrawNumbers(level, session))
                    Show(std::move(level), history, session);
                ImGui::EndDisabled();
            }
            else
                ImGui::Text("%zu things", m_selection.size());

            const bool isOnlyPlayer = m_selection.size() == 1 && m_selection.front().kind == LevelItem::Kind::Player;
            ImGui::BeginDisabled(isOnlyPlayer || IsChanging());
            if (ImGui::Button("Copy"))
                Copy(history);
            ImGui::SameLine();
            if (ImGui::Button("Delete"))
                Delete(history);
            if (std::ranges::contains(m_selection, LevelItem::Kind::Grove, &LevelItem::kind))
            {
                ImGui::SameLine();
                if (ImGui::Button("Take Apart"))
                    TakeApart(history, session);
                ImGui::SetItemTooltip("Makes single plants of the grove, to move and delete them one by one");
            }
            ImGui::EndDisabled();
        }
        ImGui::End();

        // A number is finished when its field is let go.
        if (m_changedLevel.has_value() && m_action == Action::None && !ImGui::IsAnyItemActive())
            Commit(history);
    }

    bool SelectTool::DrawNumbers(Level& level, const Gameplay::GameSession& session)
    {
        const LevelItem& item = m_selection.front();
        ItemPlace place = Gameplay::GetItemPlace(level, item);

        bool isPlaceChanged = ImGui::DragFloat("X", &place.place.x, 0.05f, -Gameplay::MaxLevelReach, Gameplay::MaxLevelReach,
                                               "%.2f m", ImGuiSliderFlags_AlwaysClamp);
        isPlaceChanged |= ImGui::DragFloat("Z", &place.place.y, 0.05f, -Gameplay::MaxLevelReach, Gameplay::MaxLevelReach,
                                           "%.2f m", ImGuiSliderFlags_AlwaysClamp);
        isPlaceChanged |= ImGui::DragFloat("Rotation", &place.headingInDegrees, 0.5f, 0.0f, 0.0f, "%.1f deg");
        const bool isThing = item.kind == LevelItem::Kind::Plant || item.kind == LevelItem::Kind::Prop;
        if (isThing && CanGrow(level, item))
        {
            float percent = place.scale * 100.0f;
            if (ImGui::DragFloat("Size", &percent, 0.5f, Gameplay::MinThingScale * 100.0f, Gameplay::MaxThingScale * 100.0f,
                                 "%.0f %%", ImGuiSliderFlags_AlwaysClamp))
            {
                place.scale = percent / 100.0f;
                isPlaceChanged = true;
            }
        }
        if (isPlaceChanged)
            level = SetItemPlace(level, item, place);

        bool isSizeChanged = false;
        if (item.kind == LevelItem::Kind::Fence)
            isSizeChanged = ImGui::DragInt("Sections", &level.fences[item.index].sectionCount, 0.1f, 1,
                                           Gameplay::MaxFenceSectionCount, "%d", ImGuiSliderFlags_AlwaysClamp);
        else if (item.kind == LevelItem::Kind::Grove)
        {
            Gameplay::Grove& grove = level.groves[item.index];
            isSizeChanged = ImGui::DragFloat2("Radii", &grove.radii.x, 0.1f, Gameplay::MinEllipseRadius,
                                              Gameplay::MaxEllipseRadius, "%.1f m", ImGuiSliderFlags_AlwaysClamp);
            isSizeChanged |= ImGui::DragInt("Density", &grove.densityInPercent, 1.0f, Gameplay::MinGroveDensity,
                                            Gameplay::MaxGroveDensity, "%d %%", ImGuiSliderFlags_AlwaysClamp);
            isSizeChanged |=
                ImGui::DragInt("Variant", &grove.seed, 0.1f, 1, Gameplay::MaxGroveSeed, "%d", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SetItemTooltip("Another number puts the plants at other places");
        }
        else if (item.kind == LevelItem::Kind::Block)
            isSizeChanged = ImGui::DragFloat3("Size", &level.blocks[item.index].size.x, 0.05f, Gameplay::MinBlockSize,
                                              Gameplay::MaxBlockSize, "%.1f m", ImGuiSliderFlags_AlwaysClamp);
        bool isEnemyChanged = false;
        if (item.kind == LevelItem::Kind::Enemy)
        {
            isEnemyChanged = m_routeTool.DrawFields(level.enemies[item.index]);
            isEnemyChanged |= DrawRangeFields(level.enemies[item.index], session.GetUsualRanges());
        }

        return isPlaceChanged || isSizeChanged || isEnemyChanged;
    }
}
