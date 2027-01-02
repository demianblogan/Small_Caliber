#include "Editor/DrivingView.h"

#include "Core/Time/Clock.h"
#include "Gameplay/DrivingMap.h"
#include "Gameplay/WaySearch.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::DrivingMap;
    using Gameplay::Hindrance;

    namespace
    {
        constexpr ImU32 ClosedColor = IM_COL32(255, 40, 30, 110);
        constexpr ImU32 SmallTreeColor = IM_COL32(20, 90, 30, 150);
        constexpr ImU32 LightColor = IM_COL32(255, 140, 0, 120);
        constexpr ImU32 WaterColor = IM_COL32(40, 120, 255, 110);
        constexpr ImU32 NarrowColor = IM_COL32(255, 230, 0, 70);

        constexpr ImU32 PlayerColor = IM_COL32(255, 255, 255, 130);
        constexpr ImU32 EnemyColor = IM_COL32(220, 60, 255, 130);
        constexpr ImU32 WreckColor = IM_COL32(20, 20, 20, 150);

        constexpr ImU32 Opaque = IM_COL32_A_MASK;

        // 0 for open ground.
        ImU32 ChooseColor(const DrivingMap& map, glm::ivec2 cell)
        {
            if (map.IsClosed(cell))
                return ClosedColor;
            if (map.IsBlockedBy(Hindrance::SmallTree, cell))
                return SmallTreeColor;
            if (map.IsBlockedBy(Hindrance::Light, cell))
                return LightColor;
            if (map.IsWet(cell))
                return WaterColor;
            if (map.IsNarrow(cell))
                return NarrowColor;

            return 0;
        }

        // Nothing if a part of it is behind the camera.
        void DrawQuad(const LevelPainter& painter, const std::array<glm::vec2, 4>& corners, ImU32 color, bool hasEdge)
        {
            std::array<ImVec2, 4> places;
            for (std::size_t index = 0; index < corners.size(); ++index)
            {
                const std::optional<ImVec2> place = painter.FindPlace(PutOnGround(corners[index]));
                if (!place.has_value())
                    return;

                places[index] = *place;
            }

            ImDrawList* drawList = ImGui::GetBackgroundDrawList();
            drawList->AddQuadFilled(places[0], places[1], places[2], places[3], color);
            if (hasEdge)
                drawList->AddQuad(places[0], places[1], places[2], places[3], color | Opaque, ImGui::GetFontSize() * 0.12f);
        }

        // Neighbors of the same color become one stripe: single cells would be thousands.
        void DrawMap(const LevelPainter& painter, const DrivingMap& map, glm::vec2 middle)
        {
            constexpr glm::vec2 ViewReach(32.0f, 24.0f); // In meters, a little more than the camera sees

            const auto drawStripe = [&](glm::ivec2 first, int end, ImU32 color)
            {
                const glm::vec2 start = map.GetPlace(first) - DrivingMap::CellSize * 0.5f;
                const glm::vec2 size(static_cast<float>(end - first.x) * DrivingMap::CellSize, DrivingMap::CellSize);
                DrawQuad(painter, {start, start + glm::vec2(size.x, 0.0f), start + size, start + glm::vec2(0.0f, size.y)},
                         color, false);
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

        void DrawHulls(const LevelPainter& painter, std::span<const Gameplay::GameSession::HullShape> hulls)
        {
            for (const Gameplay::GameSession::HullShape& hull : hulls)
            {
                // The heading is 0 when the tank looks to -Z and grows counter-clockwise.
                const glm::vec2 right = glm::vec2(std::cos(hull.heading), -std::sin(hull.heading)) * hull.size.x * 0.5f;
                const glm::vec2 back = glm::vec2(std::sin(hull.heading), std::cos(hull.heading)) * hull.size.y * 0.5f;
                const ImU32 color = hull.isWreck ? WreckColor : hull.isPlayer ? PlayerColor : EnemyColor;
                DrawQuad(painter,
                         {hull.place - right - back, hull.place + right - back, hull.place + right + back,
                          hull.place - right + back},
                         color, true);
            }
        }

        void DrawLegend()
        {
            struct Entry
            {
                ImU32 color = 0;
                const char* text = nullptr;
            };

            constexpr std::array GroundEntries{
                Entry{.color = ClosedColor, .text = "Closed: the middle of a tank cannot get here"},
                Entry{.color = NarrowColor, .text = "Narrow: open, but right beside something closed"},
                Entry{.color = LightColor, .text = "Light things: the tank crushes them"},
                Entry{.color = SmallTreeColor, .text = "Small trees: they fall, but slow the tank down"},
                Entry{.color = WaterColor, .text = "Shallow water: the tank drives through it"},
                Entry{.color = 0, .text = "No color: open ground"},
            };
            constexpr std::array HullEntries{
                Entry{.color = PlayerColor, .text = "Your tank"},
                Entry{.color = EnemyColor, .text = "Enemy"},
                Entry{.color = WreckColor, .text = "Wreck: it can be pushed away"},
            };
            const auto drawEntries = [](std::span<const Entry> entries)
            {
                const float size = ImGui::GetTextLineHeight();
                for (const Entry& entry : entries)
                {
                    const ImVec2 corner = ImGui::GetCursorScreenPos();
                    const ImVec2 end(corner.x + size, corner.y + size);
                    if (entry.color != 0)
                        ImGui::GetWindowDrawList()->AddRectFilled(corner, end, entry.color | Opaque);
                    ImGui::GetWindowDrawList()->AddRect(corner, end, IM_COL32(255, 255, 255, 110));
                    ImGui::Dummy(ImVec2(size, size));
                    ImGui::SameLine();
                    ImGui::TextUnformatted(entry.text);
                }
            };

            // At first at the right edge: the windows of the console open at the left.
            const ImVec2 screen = ImGui::GetMainViewport()->Size;
            ImGui::SetNextWindowPos(ImVec2(screen.x - ImGui::GetFontSize(), screen.y * 0.5f), ImGuiCond_FirstUseEver,
                                    ImVec2(1.0f, 0.5f));
            constexpr ImGuiWindowFlags Flags =
                ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoFocusOnAppearing;
            if (ImGui::Begin("Passability map", nullptr, Flags))
            {
                ImGui::SeparatorText("Ground");
                drawEntries(GroundEntries);
                ImGui::SeparatorText("Hulls: what touches other things");
                drawEntries(HullEntries);
            }
            ImGui::End();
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

        // One line around everything where the crew notices a player: a sector to the front and a circle around the tank.
        std::vector<glm::vec3> CreateSenseOutline(const Gameplay::GameSession::EnemySensing& enemy)
        {
            constexpr int CornerCount = 96;

            std::vector<glm::vec3> points;
            const auto addArc = [&](float start, float end, float radius)
            {
                const float share = (end - start) / glm::radians(360.0f);
                const int count = std::max(static_cast<int>(share * static_cast<float>(CornerCount)), 1);
                for (int index = 0; index <= count; ++index)
                {
                    // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
                    const float angle =
                        enemy.heading + glm::mix(start, end, static_cast<float>(index) / static_cast<float>(count));
                    points.push_back(PutOnGround(enemy.place - glm::vec2(std::sin(angle), std::cos(angle)) * radius));
                }
            };
            const float halfAngle = enemy.ranges.sightAngle * 0.5f;
            addArc(-halfAngle, halfAngle, std::max(enemy.ranges.sightRadius, enemy.ranges.engineRadius));
            addArc(halfAngle, glm::radians(360.0f) - halfAngle, enemy.ranges.engineRadius);

            return points;
        }

        void DrawSenses(const LevelPainter& painter, std::span<const Gameplay::GameSession::EnemySensing> enemies)
        {
            constexpr float SightWidth = 0.18f; // In heights of the text
            constexpr float ShotWidth = 0.08f;
            constexpr ImU32 ShotColor = IM_COL32(90, 190, 255, 200);

            for (const Gameplay::GameSession::EnemySensing& enemy : enemies)
            {
                painter.DrawOutline(CreateEllipse(enemy.place, glm::vec2(enemy.ranges.shotRadius), 0.0f), ShotColor,
                                    ShotWidth);

                ImU32 color = IM_COL32(255, 255, 255, 220);
                if (enemy.isPlayerNoticed)
                    color = IM_COL32(255, 50, 40, 255);
                else if (enemy.isSuspicious)
                    color = IM_COL32(255, 170, 30, 255);
                painter.DrawOutline(CreateSenseOutline(enemy), color, SightWidth);
            }
        }

        void DrawWayToMouse(const LevelPainter& painter, const DrivingMap& map, glm::vec2 start, glm::vec2 goal)
        {
            const Core::TimePoint searchStart = Core::Clock::now();
            const Gameplay::Way way = Gameplay::FindWay(map, start, goal);
            const std::chrono::duration<float, std::milli> searchTime = Core::Clock::now() - searchStart;

            DrawWay(painter, way.points, way.isComplete);
            if (ImGui::GetIO().WantCaptureMouse)
                return; // The mouse is in a window, which may have a tooltip of its own

            // Hangs at the mouse and never leaves the picture.
            if (ImGui::BeginTooltip())
            {
                ImGui::Text("Distance: %.1f m", static_cast<double>(Gameplay::CalculateLength(way)));
                ImGui::Text("Search time: %.2f ms", static_cast<double>(searchTime.count()));
                if (!way.isComplete)
                    ImGui::TextColored(ImVec4(1.0f, 0.45f, 0.35f, 1.0f), "This place cannot be reached");
                ImGui::EndTooltip();
            }
        }
    }

    void DrivingView::Draw(const UI::DrivingViewSettings& settings, Gameplay::GameSession& session,
                           const Renderer::Camera& camera, float aspectRatio, float interpolationFactor)
    {
        if (!settings.isMapVisible && !settings.isWayVisible && !settings.areSensesVisible && !settings.isSending)
            return;

        const LevelPainter painter(camera, aspectRatio);
        const glm::vec2 mouse = FindMouseOnGround(camera, aspectRatio);
        if (settings.isMapVisible)
        {
            DrawMap(painter, session.GetDrivingMap(), glm::vec2(camera.target.x, camera.target.z));
            DrawHulls(painter, session.GetHullShapes(interpolationFactor));
            DrawLegend();
        }
        if (settings.areSensesVisible)
            DrawSenses(painter, session.GetEnemySensing());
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

        const ImGuiViewport& viewport = *ImGui::GetMainViewport();
        const float textHeight = ImGui::GetFontSize();
        LevelPainter::DrawText(
            ImVec2(viewport.WorkPos.x + textHeight, viewport.WorkPos.y + viewport.WorkSize.y - textHeight * 2.0f),
            m_chosenEnemy.has_value() ? "Right click: send the tank there, or choose another one"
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
