#include "Editor/DrivingView.h"

#include "Core/Time/Clock.h"
#include "Gameplay/DrivingMap.h"
#include "Gameplay/WaySearch.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <format>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::DrivingMap;
    using Gameplay::Hindrance;

    namespace
    {
        // 0 for open ground.
        ImU32 ChooseColor(const DrivingMap& map, glm::ivec2 cell)
        {
            if (map.IsClosed(cell))
                return IM_COL32(255, 40, 30, 110);
            if (map.IsBlockedBy(Hindrance::SmallTree, cell))
                return IM_COL32(20, 90, 30, 150);
            if (map.IsBlockedBy(Hindrance::Light, cell))
                return IM_COL32(255, 140, 0, 120);
            if (map.IsWet(cell))
                return IM_COL32(40, 120, 255, 110);
            if (map.IsNarrow(cell))
                return IM_COL32(255, 230, 0, 70);

            return 0;
        }

        // Neighbors of the same color become one stripe: single cells would be thousands.
        void DrawMap(const LevelPainter& painter, const DrivingMap& map, glm::vec2 middle)
        {
            constexpr glm::vec2 ViewReach(32.0f, 24.0f); // In meters, a little more than the camera sees

            const auto drawStripe = [&](glm::ivec2 first, int end, ImU32 color)
            {
                const glm::vec2 start = map.GetPlace(first) - DrivingMap::CellSize * 0.5f;
                const glm::vec2 size(static_cast<float>(end - first.x) * DrivingMap::CellSize, DrivingMap::CellSize);
                std::array<ImVec2, 4> corners;
                for (std::size_t index = 0; index < corners.size(); ++index)
                {
                    const glm::vec2 share(index == 1 || index == 2 ? 1.0f : 0.0f, index >= 2 ? 1.0f : 0.0f);
                    const std::optional<ImVec2> place = painter.FindPlace(PutOnGround(start + size * share));
                    if (!place.has_value())
                        return;

                    corners[index] = *place;
                }
                ImGui::GetBackgroundDrawList()->AddQuadFilled(corners[0], corners[1], corners[2], corners[3], color);
            };

            const glm::ivec2 first = glm::max(map.FindCell(middle - ViewReach), glm::ivec2(0));
            const glm::ivec2 last = glm::min(map.FindCell(middle + ViewReach), map.GetCellCount() - 1);
            for (int row = first.y; row <= last.y; ++row)
            {
                glm::ivec2 stripeStart(first.x, row);
                ImU32 color = 0;
                for (int column = first.x; column <= last.x + 1; ++column)
                {
                    const ImU32 next = column <= last.x ? ChooseColor(map, glm::ivec2(column, row)) : 0;
                    if (next == color)
                        continue;

                    if (color != 0)
                        drawStripe(stripeStart, column, color);
                    stripeStart.x = column;
                    color = next;
                }
            }
        }

        void DrawWay(const LevelPainter& painter, std::span<const glm::vec2> points, bool isComplete)
        {
            constexpr float LineWidth = 0.2f; // In heights of the text
            constexpr float DotRadius = 0.25f;

            const ImU32 color = isComplete ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 80, 60, 255);
            for (std::size_t index = 1; index < points.size(); ++index)
                painter.DrawLine(PutOnGround(points[index - 1]), PutOnGround(points[index]), color, LineWidth);
            for (const glm::vec2 point : points)
                painter.DrawDot(PutOnGround(point), DotRadius, color);
        }

        void DrawWayToMouse(const LevelPainter& painter, const DrivingMap& map, glm::vec2 start, glm::vec2 goal)
        {
            const Core::TimePoint searchStart = Core::Clock::now();
            const Gameplay::Way way = Gameplay::FindWay(map, start, goal);
            const std::chrono::duration<float, std::milli> searchTime = Core::Clock::now() - searchStart;

            DrawWay(painter, way.points, way.isComplete);
            const std::string text = std::format("{:.1f} m, found in {:.2f} ms{}", Gameplay::CalculateLength(way),
                                                 searchTime.count(), way.isComplete ? "" : ", the goal cannot be reached");

            // Beside the mouse, but never over the right edge of the picture.
            const ImVec2 mouse = ImGui::GetIO().MousePos;
            const float gap = ImGui::GetFontSize();
            const float lastX = ImGui::GetIO().DisplaySize.x - ImGui::CalcTextSize(text.c_str()).x - gap;
            LevelPainter::DrawText(ImVec2(std::min(mouse.x + gap, lastX), mouse.y + gap), text.c_str());
        }
    }

    void DrivingView::Draw(const UI::DrivingViewSettings& settings, Gameplay::GameSession& session,
                           const Renderer::Camera& camera, float aspectRatio)
    {
        if (!settings.isMapVisible && !settings.isWayVisible && !settings.isSending)
            return;

        const LevelPainter painter(camera, aspectRatio);
        const glm::vec2 mouse = FindMouseOnGround(camera, aspectRatio);
        if (settings.isMapVisible)
            DrawMap(painter, session.GetDrivingMap(), glm::vec2(camera.target.x, camera.target.z));
        if (settings.isWayVisible)
            DrawWayToMouse(painter, session.GetDrivingMap(), session.GetPlayerPlace(), mouse);
        if (settings.isSending)
            SendEnemies(painter, session, mouse);
    }

    void DrivingView::SendEnemies(const LevelPainter& painter, Gameplay::GameSession& session, glm::vec2 mouse)
    {
        constexpr float TankRadius = 2.5f; // In meters, for the mouse and the mark

        const std::vector<Gameplay::GameSession::EnemyDriving> enemies = session.GetEnemyDriving();
        if (m_chosenEnemy.has_value() && *m_chosenEnemy >= enemies.size())
            m_chosenEnemy.reset(); // Another level

        for (const Gameplay::GameSession::EnemyDriving& enemy : enemies)
            DrawWay(painter, enemy.way, enemy.isGoalReachable);

        if (m_chosenEnemy.has_value())
            painter.DrawOutline(CreateEllipse(enemies[*m_chosenEnemy].place, glm::vec2(TankRadius), 0.0f), PlaceMarkColor,
                                PlaceMarkWidth);
        LevelPainter::DrawHint(m_chosenEnemy.has_value() ? "Right click: send the tank there, or choose another one"
                                                         : "Right click on an enemy: choose it");

        if (!ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::GetIO().WantCaptureMouse)
            return;

        const auto clicked =
            std::ranges::find_if(enemies, [&](const auto& enemy) { return glm::distance(enemy.place, mouse) < TankRadius; });
        if (clicked != enemies.end())
            m_chosenEnemy = static_cast<std::size_t>(clicked - enemies.begin());
        else if (m_chosenEnemy.has_value())
            session.SendEnemy(*m_chosenEnemy, mouse);
    }
}
