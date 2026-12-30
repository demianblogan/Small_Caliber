#include "Editor/CurveTool.h"

#include "Editor/LevelChanges.h"
#include "Gameplay/LevelBuilding.h"
#include "Input/Key.h"
#include "World/GroundMap.h"

#include <glm/geometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;

    namespace
    {
        constexpr ImU32 ChosenColor = IM_COL32(93, 255, 159, 255);
        constexpr ImU32 MistakeColor = IM_COL32(255, 90, 77, 255);

        // In heights of the text.
        constexpr float LineWidth = 0.16f;
        constexpr float EdgeWidth = 0.1f;
        constexpr float PointSize = 0.35f;

        struct KindText
        {
            CurveKind kind;
            const char* name;
            ImU32 color;
        };

        // In the order of CurveKind.
        constexpr std::array Kinds{KindText{CurveKind::Road, "Road", IM_COL32(255, 211, 77, 255)},
                                   KindText{CurveKind::Brook, "Brook", IM_COL32(150, 225, 255, 255)},
                                   KindText{CurveKind::River, "River", IM_COL32(77, 163, 255, 255)}};

        const KindText& GetText(CurveKind kind)
        {
            return Kinds[static_cast<std::size_t>(std::to_underlying(kind))];
        }

        // The direction of a curve at one of its places.
        glm::vec2 FindDirection(std::span<const glm::vec2> curve, std::size_t index)
        {
            const glm::vec2 way = curve[std::min(index + 1, curve.size() - 1)] - curve[index > 0 ? index - 1 : 0];

            return way / std::max(glm::length(way), 0.001f);
        }

        // The shift is in meters, to one side of the curve.
        void DrawLineBeside(const LevelPainter& painter, std::span<const glm::vec2> curve, float shift, ImU32 color,
                            float width)
        {
            const auto findPlace = [&](std::size_t index)
            {
                const glm::vec2 direction = FindDirection(curve, index);

                return PutOnGround(curve[index] + glm::vec2(-direction.y, direction.x) * shift);
            };
            for (std::size_t index = 0; index + 1 < curve.size(); ++index)
                painter.DrawLine(findPlace(index), findPlace(index + 1), color, width);
        }

        // Behind the border a stream goes on by itself, see CreateGroundMap().
        bool IsEndSeen(const Curve& curve, const Level& level)
        {
            const World::LevelSize size = Gameplay::CalculateLevelSize(level);
            const auto isInside = [&size](glm::vec2 end)
            { return std::abs(end.x) < size.width * 0.5f && std::abs(end.y) < size.depth * 0.5f; };

            return isInside(curve.points.front()) || isInside(curve.points.back());
        }

        // Shows where the water flows.
        void DrawArrows(const LevelPainter& painter, std::span<const glm::vec2> curve, ImU32 color)
        {
            constexpr float Distance = 8.0f; // All lengths are in meters
            constexpr float Size = 0.9f;

            float way = Distance * 0.5f; // Up to the next arrow
            for (std::size_t index = 0; index + 1 < curve.size(); ++index)
            {
                way -= glm::distance(curve[index], curve[index + 1]);
                if (way > 0.0f)
                    continue;

                way = Distance;
                const glm::vec2 along = FindDirection(curve, index) * Size;
                const glm::vec2 across(-along.y, along.x);
                for (const float side : {-1.0f, 1.0f})
                    painter.DrawLine(PutOnGround(curve[index] - along + across * side), PutOnGround(curve[index]), color,
                                     LineWidth);
            }
        }
    }

    void CurveTool::Reset() noexcept
    {
        m_action = Action::None;
        m_chosenCurve.reset();
        m_chosenPoint.reset();
        m_draft.reset();
        m_isDrawing = false;
        m_mistake.clear();
    }

    bool CurveTool::Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                           LevelHistory& history)
    {
        using Input::Key;

        const bool isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Key::Escape));
        const Keys keys{
            .isShiftHeld = devices.keyboard.IsKeyHeld(Key::LeftShift) || devices.keyboard.IsKeyHeld(Key::RightShift),
            .isDeletePressed = m_deletePress.Update(devices.keyboard.IsKeyHeld(Key::Delete)),
            .isEnterPressed = m_enterPress.Update(devices.keyboard.IsKeyHeld(Key::Enter)),
        };
        if (isCancelPressed)
        {
            const bool isAnythingChosen = m_chosenCurve.has_value() || IsChanging();
            Reset();

            return isAnythingChosen;
        }

        m_isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        if (ImGui::IsMousePosValid())
            m_mouseOnGround = FindMouseOnGround(camera, aspectRatio);

        const LevelPainter painter(camera, aspectRatio);
        if (m_isDrawing)
            ContinueDrawing(painter, keys, history);
        else if (m_action != Action::None)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                Move(history.GetLevel());
            else
            {
                m_action = Action::None;
                Commit(history);
            }
        }
        else if (IsChanging())
            return true; // In the window
        else if (keys.isDeletePressed && m_chosenCurve.has_value())
            Delete(history);
        else if (m_isMouseOverLevel && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            PressButton(painter, history.GetLevel(), keys.isShiftHeld);

        return true;
    }

    bool CurveTool::IsChanging() const noexcept
    {
        return m_action != Action::None || m_draft.has_value();
    }

    void CurveTool::Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history)
    {
        DrawCurves(LevelPainter(camera, aspectRatio), history.GetLevel());
        DrawWindow(history);

        const char* hint = "Click: choose a road or a stream   Esc: stop";
        if (m_isDrawing)
            hint = "Click: next point   Double click or Enter: finish   Del: take the last point back   Esc: give it up";
        else if (m_action != Action::None)
            hint = "Esc: give it up";
        else if (m_chosenCurve.has_value())
            hint = "Drag a point or the whole line: move   Double click: new point   Shift + click: make it longer   "
                   "Del: remove   Esc: stop";
        LevelPainter::DrawHint(hint);
    }

    void CurveTool::StartDrawing(CurveKind kind)
    {
        // Another kind in the middle of a line keeps its points.
        Curve draft = m_isDrawing ? ChangeKind(*m_draft, kind) : Curve{.kind = kind, .width = GetWidthLimits(kind).usual};
        Reset();
        m_draft = std::move(draft);
        m_isDrawing = true;
    }

    void CurveTool::ContinueDrawing(const LevelPainter& painter, const Keys& keys, LevelHistory& history)
    {
        std::vector<glm::vec2>& points = m_draft->points;
        if (keys.isDeletePressed && !points.empty())
            points.pop_back();

        const bool isClicked = m_isMouseOverLevel && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        const bool isAtLastPoint = !points.empty() && painter.IsMouseAt(PutOnGround(points.back()));
        if (isClicked && !isAtLastPoint)
        {
            points.push_back(RoundPlace(m_mouseOnGround));
            if (points.size() >= 2 && FindCurveMistake(*m_draft).has_value())
                points.pop_back(); // It was red at the mouse
        }

        // The first click of a double click has made the last point already.
        if (points.size() >= 2 && (keys.isEnterPressed || (isClicked && isAtLastPoint)))
        {
            m_isDrawing = false;
            Commit(history);
        }
    }

    void CurveTool::PressButton(const LevelPainter& painter, const Level& level, bool isShiftHeld)
    {
        m_mistake.clear();
        m_startOnGround = m_mouseOnGround;
        if (m_chosenCurve.has_value())
        {
            const Curve curve = GetCurve(level, *m_chosenCurve);
            m_chosenPoint = FindPoint(painter, curve);
            if (m_chosenPoint.has_value())
            {
                m_action = Action::MovingPoint;
                return;
            }
            if (isShiftHeld)
            {
                HoldPoint(AppendPoint(curve, m_mouseOnGround));
                return;
            }
        }

        const std::optional<CurveID> found = FindCurve(painter, level);
        const bool isChosenAlready = found.has_value() && found == m_chosenCurve;
        m_chosenCurve = found;
        if (!found.has_value())
            return;

        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            HoldPoint(InsertPoint(GetCurve(level, *found), m_mouseOnGround));
        else if (isChosenAlready) // Or the first click on a river could pull it away
            m_action = Action::MovingCurve;
    }

    void CurveTool::HoldPoint(NewPoint added)
    {
        // It can be pulled at once.
        m_draft = std::move(added.curve);
        m_chosenPoint = added.point;
        m_action = Action::MovingPoint;
    }

    void CurveTool::Move(const Level& level)
    {
        // A click alone moves nothing.
        if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            return;

        if (m_action == Action::MovingPoint)
            m_draft = MovePoint(GetChosenCurve(level), *m_chosenPoint, m_mouseOnGround);
        else
            m_draft = MoveCurve(GetCurve(level, *m_chosenCurve), m_mouseOnGround - m_startOnGround);
    }

    void CurveTool::Delete(LevelHistory& history)
    {
        const Curve curve = GetCurve(history.GetLevel(), *m_chosenCurve);
        if (m_chosenPoint.has_value() && curve.points.size() > 2)
        {
            m_draft = RemovePoint(curve, *m_chosenPoint);
            m_chosenPoint.reset();
            Commit(history);
            return;
        }

        history.Add(RemoveCurve(history.GetLevel(), *m_chosenCurve), {}, {});
        Reset();
    }

    void CurveTool::Commit(LevelHistory& history)
    {
        if (!m_draft.has_value())
            return;

        const Curve curve = *std::exchange(m_draft, std::nullopt);
        m_mistake = FindCurveMistake(curve).value_or(std::string());
        if (!m_mistake.empty())
        {
            m_chosenPoint.reset(); // A new point is not there
            return;
        }
        if (m_chosenCurve.has_value() && GetCurve(history.GetLevel(), *m_chosenCurve) == curve)
            return;

        ChangedCurve changed = m_chosenCurve.has_value() ? ReplaceCurve(history.GetLevel(), *m_chosenCurve, curve)
                                                         : AddCurve(history.GetLevel(), curve);
        m_chosenCurve = changed.id;
        history.Add(std::move(changed.level), {}, {});
    }

    Curve CurveTool::GetChosenCurve(const Level& level) const
    {
        return m_draft.has_value() ? *m_draft : GetCurve(level, *m_chosenCurve);
    }

    std::optional<std::size_t> CurveTool::FindPoint(const LevelPainter& painter, const Curve& curve)
    {
        for (std::size_t point = 0; point < curve.points.size(); ++point)
            if (painter.IsMouseAt(PutOnGround(curve.points[point])))
                return point;

        return std::nullopt;
    }

    std::optional<CurveID> CurveTool::FindCurve(const LevelPainter& painter, const Level& level) const
    {
        std::optional<CurveID> found;
        float shortest = std::numeric_limits<float>::max();
        for (const CurveID id : CollectCurves(level))
        {
            const Curve curve = GetCurve(level, id);
            const glm::vec2 nearest = FindNearestPlace(curve.points, m_mouseOnGround).place;
            const float distance = glm::distance(nearest, m_mouseOnGround);
            if (distance > curve.width * 0.5f && !painter.IsMouseAt(PutOnGround(nearest)))
                continue;
            if (id == m_chosenCurve)
                return id;

            if (distance < shortest)
            {
                shortest = distance;
                found = id;
            }
        }

        return found;
    }

    void CurveTool::DrawCurves(const LevelPainter& painter, const Level& level) const
    {
        const std::optional<CurveID> hovered = m_isMouseOverLevel && !IsChanging() ? FindCurve(painter, level) : std::nullopt;
        for (const CurveID id : CollectCurves(level))
        {
            if (id == m_chosenCurve)
                continue;

            const Curve curve = GetCurve(level, id);
            const ImU32 color = id == hovered ? IM_COL32_WHITE : GetText(curve.kind).color;
            const std::vector<glm::vec2> line = World::CreateCurve(curve.points);
            DrawLineBeside(painter, line, 0.0f, color, LineWidth);
            if (curve.kind != CurveKind::Road)
                DrawArrows(painter, line, color);
        }

        if (m_isDrawing)
        {
            // As it would be after a click.
            Curve curve = *m_draft;
            const bool isAtLastPoint = !curve.points.empty() && painter.IsMouseAt(PutOnGround(curve.points.back()));
            if (m_isMouseOverLevel && !isAtLastPoint)
                curve.points.push_back(m_mouseOnGround);
            DrawChangedCurve(painter, curve);
        }
        else if (m_chosenCurve.has_value())
            DrawChangedCurve(painter, GetChosenCurve(level));
    }

    void CurveTool::DrawChangedCurve(const LevelPainter& painter, const Curve& curve) const
    {
        const bool isGood = curve.points.size() < 2 || !FindCurveMistake(curve).has_value();
        const ImU32 color = isGood ? ChosenColor : MistakeColor;
        if (curve.points.size() >= 2)
        {
            const std::vector<glm::vec2> line = World::CreateCurve(curve.points);
            DrawLineBeside(painter, line, 0.0f, color, LineWidth);
            for (const float side : {-0.5f, 0.5f})
                DrawLineBeside(painter, line, curve.width * side, color, EdgeWidth);
            if (curve.kind != CurveKind::Road)
                DrawArrows(painter, line, color);
        }

        const bool canPointBeHeld = m_isMouseOverLevel && !IsChanging();
        const std::optional<std::size_t> hovered = canPointBeHeld ? FindPoint(painter, curve) : std::nullopt;
        for (std::size_t point = 0; point < curve.points.size(); ++point)
        {
            const bool isBright = hovered == point || m_chosenPoint == point;
            painter.DrawDot(PutOnGround(curve.points[point]), PointSize, isBright ? IM_COL32_WHITE : color);
        }
    }

    void CurveTool::DrawWindow(LevelHistory& history)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(
            ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - fontSize, viewport->WorkPos.y + fontSize * 0.5f),
            ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(fontSize * 18.0f, 0.0f), ImVec2(fontSize * 18.0f, viewport->WorkSize.y));
        if (ImGui::Begin("Roads and Water", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            // The mouse on the level may change the same numbers at this moment.
            ImGui::BeginDisabled(m_action != Action::None);

            ImGui::SeparatorText("Draw a New One");
            ImGui::PushID("New");
            for (const KindText& text : Kinds)
            {
                if (text.kind != Kinds.front().kind)
                    ImGui::SameLine();
                if (DrawChoice(text.name, m_isDrawing && m_draft->kind == text.kind))
                    StartDrawing(text.kind);
            }
            ImGui::PopID();

            if (!m_isDrawing && m_chosenCurve.has_value())
                DrawNumbers(history);
            if (!m_mistake.empty())
            {
                ImGui::PushStyleColor(ImGuiCol_Text, MistakeColor);
                ImGui::TextWrapped("Not changed: %s", m_mistake.c_str());
                ImGui::PopStyleColor();
            }
            ImGui::EndDisabled();
        }
        ImGui::End();
    }

    void CurveTool::DrawNumbers(LevelHistory& history)
    {
        const Curve before = GetChosenCurve(history.GetLevel());
        Curve curve = before;

        ImGui::PushItemWidth(ImGui::GetFontSize() * 11.0f);
        ImGui::SeparatorText("Chosen");
        ImGui::PushID("Chosen");
        for (const KindText& text : Kinds)
        {
            if (text.kind != Kinds.front().kind)
                ImGui::SameLine();
            if (DrawChoice(text.name, curve.kind == text.kind))
                curve = ChangeKind(curve, text.kind);
        }
        ImGui::PopID();

        const WidthLimits limits = GetWidthLimits(curve.kind);
        ImGui::DragFloat("Width", &curve.width, 0.05f, limits.min, limits.max, "%.1f m", ImGuiSliderFlags_AlwaysClamp);
        if (curve.kind == CurveKind::Road)
            ImGui::Checkbox("Grass in the Middle", &curve.hasGrassStrip);
        else
        {
            ImGui::Checkbox("Stones at the Banks", &curve.hasEdgeStones);
            if (ImGui::Button("Turn the Current"))
            {
                curve = TurnAround(curve);
                m_chosenPoint.reset(); // The points have other numbers now
            }
            if (IsEndSeen(curve, history.GetLevel()))
                ImGui::TextWrapped("The water ends inside of the level. Pull the end over the border");
        }

        if (m_chosenPoint.has_value() && *m_chosenPoint < curve.points.size())
        {
            ImGui::SeparatorText("Point");
            constexpr float Reach = Gameplay::MaxLevelReach;
            glm::vec2 place = curve.points[*m_chosenPoint];
            bool isMoved = ImGui::DragFloat("X", &place.x, 0.1f, -Reach, Reach, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
            isMoved |= ImGui::DragFloat("Z", &place.y, 0.1f, -Reach, Reach, "%.2f m", ImGuiSliderFlags_AlwaysClamp);
            if (isMoved)
                curve = MovePoint(curve, *m_chosenPoint, place);
        }
        ImGui::PopItemWidth();

        if (curve != before)
            m_draft = curve;
        else if (m_draft.has_value() && m_action == Action::None && !ImGui::IsAnyItemActive())
            Commit(history); // The field was let go

        ImGui::Separator();
        ImGui::BeginDisabled(IsChanging());
        const bool canRemovePoint = m_chosenPoint.has_value() && before.points.size() > 2;
        if (canRemovePoint && ImGui::Button("Remove Point"))
            Delete(history);
        if (canRemovePoint)
            ImGui::SameLine();
        if (ImGui::Button("Delete Whole") && m_chosenCurve.has_value())
        {
            m_chosenPoint.reset();
            Delete(history);
        }
        ImGui::EndDisabled();
    }
}
