#include "Editor/RouteTool.h"

#include "Editor/Inspector.h"
#include "Editor/LevelChanges.h"
#include "Editor/RouteChanges.h"
#include "Gameplay/DrivingMap.h"
#include "Gameplay/GroundShapes.h"
#include "Gameplay/WaySearch.h"
#include "Input/Key.h"
#include "UI/PropertyRows.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyOrder;
    using Gameplay::EnemyPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;

    namespace
    {
        constexpr ImU32 RouteColor = IM_COL32(255, 255, 255, 255);
        constexpr ImU32 OtherRouteColor = IM_COL32(255, 255, 255, 90);
        constexpr ImU32 MistakeColor = IM_COL32(255, 90, 77, 255);

        // In heights of the text.
        constexpr float LineWidth = 0.16f;
        constexpr float OtherLineWidth = 0.1f;
        constexpr float PointSize = 0.35f;

        void DrawLines(const LevelPainter& painter, std::span<const glm::vec2> points, ImU32 color, float width)
        {
            for (std::size_t index = 1; index < points.size(); ++index)
                painter.DrawLine(PutOnGround(points[index - 1]), PutOnGround(points[index]), color, width);
        }

        // In the middle of a line, or two of them if the tank also comes back this way.
        void DrawArrow(const LevelPainter& painter, std::span<const glm::vec2> points, bool isBothWays, ImU32 color)
        {
            constexpr float Size = 0.9f; // In meters

            // The longest straight part has the most room.
            glm::vec2 start(0.0f);
            glm::vec2 end(0.0f);
            for (std::size_t index = 1; index < points.size(); ++index)
                if (glm::distance(points[index - 1], points[index]) > glm::distance(start, end))
                {
                    start = points[index - 1];
                    end = points[index];
                }
            const float length = glm::distance(start, end);
            if (length < Size * 3.0f)
                return;

            const glm::vec2 along = (end - start) / length * Size;
            const glm::vec2 across(-along.y, along.x);
            const glm::vec2 middle = (start + end) * 0.5f;
            const auto draw = [&](glm::vec2 tip, glm::vec2 forward)
            {
                for (const float side : {-0.7f, 0.7f})
                    painter.DrawLine(PutOnGround(tip - forward + across * side), PutOnGround(tip), color, LineWidth);
            };
            draw(isBothWays ? middle + along * 1.2f : middle, along);
            if (isBothWays)
                draw(middle - along * 1.2f, -along);
        }
    }

    void RouteTool::Reset() noexcept
    {
        m_enemy.reset();
        m_chosenPoint.reset();
        m_draft.reset();
        m_isDrawing = false;
        m_pieces.clear();
        m_searchedPoints.clear();
    }

    bool RouteTool::Update(const Input::InputDevices& devices, const LevelPainter& painter, glm::vec2 mouseOnGround,
                           std::optional<std::size_t> enemy, LevelHistory& history)
    {
        using Input::Key;

        // Always, so that a key that was held before does not count.
        const Keys keys{
            .isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Key::Escape)) || IsRightClicked(),
            .isDeletePressed = m_deletePress.Update(devices.keyboard.IsKeyHeld(Key::Delete)),
            .isEnterPressed = m_enterPress.Update(devices.keyboard.IsKeyHeld(Key::Enter)),
        };
        m_mouseOnGround = mouseOnGround;
        if (enemy != m_enemy)
        {
            Reset();
            m_enemy = enemy;
        }
        if (!m_enemy.has_value())
            return false;

        if (m_draft.has_value())
        {
            HoldPoint(keys, history);
            return true;
        }

        const EnemyPlace& place = history.GetLevel().enemies[*m_enemy];
        if (m_chosenPoint.has_value() && *m_chosenPoint >= place.route.size())
            m_chosenPoint.reset(); // It was undone

        const bool isClicked =
            !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid() && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (m_isDrawing)
        {
            ContinueDrawing(keys, painter, isClicked, history);
            return true;
        }
        if (m_chosenPoint.has_value() && keys.isCancelPressed)
        {
            m_chosenPoint.reset();
            return true;
        }
        if (m_chosenPoint.has_value() && keys.isDeletePressed)
        {
            EnemyPlace changed = place;
            DeleteRoutePoint(changed, *m_chosenPoint);
            m_chosenPoint.reset();
            Commit(history, std::move(changed));
            return true;
        }

        return isClicked && PressButton(painter, history);
    }

    bool RouteTool::IsChanging() const noexcept
    {
        return m_draft.has_value();
    }

    void RouteTool::ContinueDrawing(const Keys& keys, const LevelPainter& painter, bool isClicked, LevelHistory& history)
    {
        EnemyPlace enemy = history.GetLevel().enemies[*m_enemy];
        if (keys.isDeletePressed && !enemy.route.empty())
        {
            DeleteRoutePoint(enemy, enemy.route.size() - 1);
            Commit(history, std::move(enemy));
            return;
        }

        // The first click of a double click has made the last point already.
        const bool isAtLastPoint = !enemy.route.empty() && painter.IsMouseAt(PutOnGround(enemy.route.back()));
        if (keys.isCancelPressed || keys.isEnterPressed || (isClicked && isAtLastPoint))
        {
            m_isDrawing = false;
            return;
        }
        if (!isClicked)
            return;

        // A click on the tank itself closes the circle.
        constexpr float TankRadius = 1.8f; // In meters
        const bool isAtTank = glm::distance(m_mouseOnGround, enemy.place) < TankRadius;
        const EnemyOrder order = Gameplay::NeedsRoute(enemy.order) ? enemy.order : m_newOrder;
        if (!isAtTank)
            AddRoutePoint(enemy, m_mouseOnGround, order);
        else if (order == EnemyOrder::Patrol && enemy.route.size() >= 2)
        {
            enemy.isRouteClosed = true;
            m_isDrawing = false;
        }
        else
            return;
        Commit(history, std::move(enemy));
    }

    void RouteTool::HoldPoint(const Keys& keys, LevelHistory& history)
    {
        if (keys.isCancelPressed)
        {
            m_draft.reset();
            return;
        }
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            if (ImGui::IsMouseDragging(ImGuiMouseButton_Left)) // A click alone moves nothing
                m_draft->route[*m_chosenPoint] = RoundPlace(m_mouseOnGround);
            return;
        }

        if (m_draft->route != history.GetLevel().enemies[*m_enemy].route)
            Commit(history, std::move(*m_draft));
        m_draft.reset();
    }

    bool RouteTool::PressButton(const LevelPainter& painter, LevelHistory& history)
    {
        const EnemyPlace& enemy = history.GetLevel().enemies[*m_enemy];
        m_chosenPoint = FindPoint(painter, enemy);
        if (m_chosenPoint.has_value())
        {
            m_draft = enemy;
            return true;
        }
        if (enemy.route.empty() || !IsMouseAtRoute(painter))
            return false;

        // One click on the line does nothing, or it would take the selection away before the second one.
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            m_draft = enemy;
            m_chosenPoint = InsertRoutePoint(*m_draft, m_mouseOnGround);
        }

        return true;
    }

    std::optional<std::size_t> RouteTool::FindPoint(const LevelPainter& painter, const EnemyPlace& enemy)
    {
        for (std::size_t index = 0; index < enemy.route.size(); ++index)
            if (painter.IsMouseAt(PutOnGround(enemy.route[index])))
                return index;

        return std::nullopt;
    }

    bool RouteTool::IsMouseAtRoute(const LevelPainter& painter) const
    {
        // The line that is seen, which goes around obstacles.
        for (const Piece& piece : m_pieces)
            for (std::size_t index = 1; index < piece.points.size(); ++index)
            {
                const glm::vec2 start = piece.points[index - 1];
                const glm::vec2 side = piece.points[index] - start;
                const float square = glm::dot(side, side);
                const float share =
                    square > 0.0f ? glm::clamp(glm::dot(m_mouseOnGround - start, side) / square, 0.0f, 1.0f) : 0.0f;
                if (painter.IsMouseAt(PutOnGround(start + side * share)))
                    return true;
            }

        return false;
    }

    void RouteTool::Commit(LevelHistory& history, EnemyPlace enemy) const
    {
        Level level = history.GetLevel();
        level.enemies[*m_enemy] = std::move(enemy);
        const Selection selection{LevelItem{LevelItem::Kind::Enemy, *m_enemy}};
        history.Add(std::move(level), selection, selection);
    }

    void RouteTool::FindPieces(const EnemyPlace& enemy, const Gameplay::GameSession& session)
    {
        std::vector<glm::vec2> points = CollectRoutePoints(enemy);
        if (points == m_searchedPoints && session.GetBuildNumber() == m_searchedBuild)
            return;

        m_pieces.clear();
        for (std::size_t index = 1; index < points.size(); ++index)
        {
            Gameplay::Way way = Gameplay::FindWay(session.GetDrivingMap(), points[index - 1], points[index]);
            const bool isPossible = way.isComplete && !way.points.empty() &&
                                    glm::distance(way.points.back(), points[index]) < Gameplay::DrivingMap::CellSize;
            m_pieces.push_back(Piece{.points = std::move(way.points), .isPossible = isPossible});
        }
        m_searchedPoints = std::move(points);
        m_searchedBuild = session.GetBuildNumber();
    }

    void RouteTool::Draw(const LevelPainter& painter, const Level& level, const Gameplay::GameSession& session)
    {
        for (std::size_t index = 0; index < level.enemies.size(); ++index)
            if (index != m_enemy)
                DrawLines(painter, CollectRoutePoints(level.enemies[index]), OtherRouteColor, OtherLineWidth);
        if (!m_enemy.has_value() || *m_enemy >= level.enemies.size())
            return;

        const EnemyPlace& enemy = m_draft.has_value() ? *m_draft : level.enemies[*m_enemy];
        FindPieces(enemy, session);
        const bool isBothWays = enemy.order == EnemyOrder::Patrol && !enemy.isRouteClosed;
        const std::vector<glm::vec2> points = CollectRoutePoints(enemy);
        for (std::size_t index = 0; index < m_pieces.size(); ++index)
        {
            const Piece& piece = m_pieces[index];
            if (piece.isPossible)
            {
                DrawLines(painter, piece.points, RouteColor, LineWidth);
                DrawArrow(painter, piece.points, isBothWays, RouteColor);
            }
            else
                DrawLines(painter, std::span(points).subspan(index, 2), MistakeColor, LineWidth);
        }
        for (std::size_t index = 0; index < enemy.route.size(); ++index)
            painter.DrawDot(PutOnGround(enemy.route[index]), PointSize, index == m_chosenPoint ? PlaceMarkColor : RouteColor);

        if (m_isDrawing && !ImGui::GetIO().WantCaptureMouse)
        {
            const glm::vec2 last = enemy.route.empty() ? enemy.place : enemy.route.back();
            painter.DrawLine(PutOnGround(last), PutOnGround(m_mouseOnGround), PlaceMarkColor, PlaceMarkWidth);
        }
    }

    bool RouteTool::DrawFields(EnemyPlace& enemy)
    {
        struct OrderText
        {
            EnemyOrder order;
            const char* name;
            const char* meaning;
        };

        constexpr std::array Orders{
            OrderText{EnemyOrder::Stand, "Idle",
                      "Stands and waits. When it notices the player it fights, drives around and follows them, and comes back "
                      "afterwards."},
            OrderText{EnemyOrder::Hold, "Hold position",
                      "Never leaves its place, also not in a fight: it only turns its turret and shoots."},
            OrderText{EnemyOrder::Patrol, "Patrol",
                      "Drives along its route again and again. When it notices the player it fights, and goes on afterwards."},
            OrderText{EnemyOrder::DriveTo, "Drive to a point", "Drives along its route once and stays at the last point."}};

        if (!BeginSection("Behavior"))
            return false;

        bool isChanged = false;
        const bool isWaitingForPoint = m_isDrawing && enemy.route.empty();
        const EnemyOrder shownOrder = isWaitingForPoint ? m_newOrder : enemy.order;
        const OrderText& shown = *std::ranges::find(Orders, shownOrder, &OrderText::order);
        UI::DrawRowName("Order");
        if (ImGui::BeginCombo("##Order", shown.name))
        {
            for (const OrderText& text : Orders)
            {
                const bool isPressed = ImGui::Selectable(text.name, text.order == shownOrder);
                ImGui::SetItemTooltip("%s", text.meaning);
                if (!isPressed || text.order == shownOrder)
                    continue;

                if (Gameplay::NeedsRoute(text.order) && enemy.route.empty())
                {
                    // The level gets the order together with the first point: a file cannot hold one without a route.
                    m_newOrder = text.order;
                    m_isDrawing = true;
                    continue;
                }
                m_isDrawing = false;
                m_chosenPoint.reset();
                isChanged = enemy.order != text.order;
                SetOrder(enemy, text.order);
            }
            ImGui::EndCombo();
        }
        ImGui::TextWrapped("%s", shown.meaning);
        if (!Gameplay::NeedsRoute(shownOrder))
            return isChanged;

        if (shownOrder == EnemyOrder::Patrol)
        {
            ImGui::BeginDisabled(enemy.route.empty());
            isChanged |=
                UI::DrawCheckboxRow("Closed circle", enemy.isRouteClosed,
                                    "From the last point the tank drives to its start. Otherwise it goes back and forth");
            ImGui::EndDisabled();
        }
        if (DrawChoice(m_isDrawing ? "Finish the route" : "Add points to the route", m_isDrawing))
        {
            m_isDrawing = !m_isDrawing;
            m_chosenPoint.reset();
        }
        if (std::ranges::contains(m_pieces, false, &Piece::isPossible))
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "The tank cannot reach a point");
        if (m_isDrawing)
            DrawKeys("Click on the ground: next point\nClick on the tank: closed circle\nDel: take the last point back\n"
                     "Right click or Esc: finish");
        else if (!enemy.route.empty())
            DrawKeys("Drag a point: move it\nDouble click on the line: new point\nDel: remove the chosen point");

        return isChanged;
    }
}
