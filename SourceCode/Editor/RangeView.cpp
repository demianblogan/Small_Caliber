#include "Editor/RangeView.h"

#include "Editor/Inspector.h"
#include "Gameplay/EnemyPost.h"
#include "Gameplay/LevelItems.h"
#include "UI/PropertyRows.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyPlace;
    using Gameplay::EnemyRanges;

    namespace
    {
        // In the order of RangeView::m_areVisible.
        enum class RangeKind
        {
            Sight,
            Engine,
            Shot,
            Post,
            Pursuit,
        };

        struct RangeLook
        {
            const char* name = nullptr;
            const char* meaning = nullptr;
            ImU32 color = 0;
        };

        constexpr std::array Looks{
            RangeLook{.name = "Sight radius",
                      .meaning = "So far the enemy sees the player, in front of its barrel",
                      .color = IM_COL32(255, 235, 90, 255)},
            RangeLook{.name = "Engine hearing radius",
                      .meaning = "So far the enemy hears the engine of the player's tank, to all sides",
                      .color = IM_COL32(255, 150, 50, 255)},
            RangeLook{.name = "Shot hearing radius",
                      .meaning = "So far the enemy hears the shots of the player and the explosions of their shells",
                      .color = IM_COL32(90, 190, 255, 255)},
            RangeLook{.name = "Noise search radius",
                      .meaning =
                          "The enemy has heard something but sees nobody: it drives there to look, but not farther from "
                          "its position than this",
                      .color = IM_COL32(120, 255, 130, 255)},
            RangeLook{.name = "Max pursuit radius",
                      .meaning = "The enemy sees the player and follows them, but not farther from its position than this",
                      .color = IM_COL32(255, 100, 220, 255)},
        };

        constexpr float LineWidth = 0.13f; // In heights of the text

        // From the tank along both sides of the sector.
        std::vector<glm::vec3> CreateSector(glm::vec2 place, float heading, float angle, float radius)
        {
            constexpr int PieceCount = 48;

            std::vector<glm::vec3> points;
            if (angle < glm::radians(359.0f))
                points.push_back(PutOnGround(place));
            for (int index = 0; index <= PieceCount; ++index)
            {
                // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
                const float share = static_cast<float>(index) / static_cast<float>(PieceCount);
                const float direction = heading + angle * (share - 0.5f);
                points.push_back(PutOnGround(place - glm::vec2(std::sin(direction), std::cos(direction)) * radius));
            }

            return points;
        }

        // Everything that is as far from the line as the radius: a circle around a single point, one border around a route.
        // Circles around the points and lines beside the pieces are drawn, but only where they are not inside of another one.
        void DrawBorderAround(const LevelPainter& painter, std::span<const glm::vec2> line, float radius, ImU32 color)
        {
            constexpr float StepLength = 1.0f; // In meters
            constexpr float Tolerance = 0.02f;
            constexpr float FullTurn = glm::radians(360.0f);

            const auto drawPiece = [&](glm::vec2 start, glm::vec2 end)
            {
                if (glm::distance(Gameplay::FindNearestPoint(line, start), start) >= radius - Tolerance &&
                    glm::distance(Gameplay::FindNearestPoint(line, end), end) >= radius - Tolerance)
                    painter.DrawLine(PutOnGround(start), PutOnGround(end), color, LineWidth);
            };

            const int circleSteps = static_cast<int>(std::ceil(FullTurn * radius / StepLength));
            for (const glm::vec2 point : line)
                for (int step = 0; step < circleSteps; ++step)
                {
                    const auto findPlace = [&](int number)
                    {
                        const float angle = FullTurn * static_cast<float>(number) / static_cast<float>(circleSteps);

                        return point + glm::vec2(std::cos(angle), std::sin(angle)) * radius;
                    };
                    drawPiece(findPlace(step), findPlace(step + 1));
                }

            for (std::size_t index = 1; index < line.size(); ++index)
            {
                const glm::vec2 way = line[index] - line[index - 1];
                const float length = glm::length(way);
                const int stepCount = static_cast<int>(std::ceil(length / StepLength));
                for (const float side : {-1.0f, 1.0f})
                {
                    const glm::vec2 start = line[index - 1] + glm::vec2(-way.y, way.x) / length * (radius * side);
                    for (int step = 0; step < stepCount; ++step)
                        drawPiece(start + way * (static_cast<float>(step) / static_cast<float>(stepCount)),
                                  start + way * (static_cast<float>(step + 1) / static_cast<float>(stepCount)));
                }
            }
        }

        void DrawEnemyRanges(const LevelPainter& painter, const EnemyPlace& enemy, const EnemyRanges& ranges,
                             const std::array<bool, Looks.size()>& areVisible)
        {
            const auto isVisible = [&](RangeKind kind) { return areVisible.at(std::to_underlying(kind)); };
            const auto drawCircle = [&](RangeKind kind, glm::vec2 middle, float radius)
            {
                if (isVisible(kind) && radius > 0.0f)
                    painter.DrawOutline(CreateEllipse(middle, glm::vec2(radius), 0.0f),
                                        Looks.at(std::to_underlying(kind)).color, LineWidth);
            };

            if (isVisible(RangeKind::Sight) && ranges.sightRadius > 0.0f)
                painter.DrawOutline(
                    CreateSector(enemy.place, glm::radians(enemy.headingInDegrees), ranges.sightAngle, ranges.sightRadius),
                    Looks.at(std::to_underlying(RangeKind::Sight)).color, LineWidth);
            drawCircle(RangeKind::Engine, enemy.place, ranges.engineRadius);
            drawCircle(RangeKind::Shot, enemy.place, ranges.shotRadius);

            const std::vector<glm::vec2> post = Gameplay::CollectPost(enemy);
            if (isVisible(RangeKind::Post) && ranges.postRadius > 0.0f)
                DrawBorderAround(painter, post, ranges.postRadius, Looks.at(std::to_underlying(RangeKind::Post)).color);
            if (isVisible(RangeKind::Pursuit) && ranges.pursuitRadius > 0.0f && !enemy.isPursuitEndless)
                DrawBorderAround(painter, post, ranges.pursuitRadius, Looks.at(std::to_underlying(RangeKind::Pursuit)).color);
        }
    }

    const char* RangeView::GetBarLabel() noexcept
    {
        return "Enemy senses";
    }

    void RangeView::DrawInBar()
    {
        constexpr const char* PopupName = "Radii around the enemies";

        if (ImGui::Button(GetBarLabel()))
            ImGui::OpenPopup(PopupName);
        ImGui::SetItemTooltip("Which radii around the enemies are shown");

        if (!ImGui::BeginPopup(PopupName))
            return;

        ImGui::SeparatorText("Shown radii");
        for (std::size_t index = 0; index < Looks.size(); ++index)
        {
            ImGui::PushStyleColor(ImGuiCol_CheckMark, Looks.at(index).color);
            ImGui::PushStyleColor(ImGuiCol_Text, Looks.at(index).color);
            ImGui::Checkbox(Looks.at(index).name, &m_areVisible.at(index));
            ImGui::PopStyleColor(2);
            ImGui::SetItemTooltip("%s", Looks.at(index).meaning);
        }
        ImGui::SeparatorText("Around");
        if (ImGui::RadioButton("The selected enemy", m_owner == Owner::Selected))
            m_owner = Owner::Selected;
        if (ImGui::RadioButton("All enemies", m_owner == Owner::Everybody))
            m_owner = Owner::Everybody;
        ImGui::EndPopup();
    }

    void RangeView::Draw(const LevelPainter& painter, const Gameplay::Level& level,
                         const Gameplay::SenseConditions& conditions, UsualRanges usualRanges,
                         const Selection& selection) const
    {
        for (std::size_t index = 0; index < level.enemies.size(); ++index)
        {
            const Gameplay::LevelItem item{Gameplay::LevelItem::Kind::Enemy, index};
            if (m_owner == Owner::Selected && !std::ranges::contains(selection, item))
                continue;

            const EnemyPlace& enemy = level.enemies[index];
            const EnemyRanges& usual = usualRanges[std::to_underlying(enemy.kind)];
            DrawEnemyRanges(painter, enemy, Gameplay::ApplyConditions(enemy.ownRanges.value_or(usual), conditions),
                            m_areVisible);
        }
    }

    bool DrawRangeFields(EnemyPlace& enemy, UsualRanges usualRanges)
    {
        if (!BeginSection("Senses"))
            return false;

        const EnemyRanges& usual = usualRanges[std::to_underlying(enemy.kind)];
        bool hasOwnRanges = enemy.ownRanges.has_value();
        bool isChanged = UI::DrawCheckboxRow("Override usual values", hasOwnRanges,
                                             "Otherwise the enemy has the numbers of its kind, see the window Units");
        if (isChanged)
            enemy.ownRanges = hasOwnRanges ? std::optional(usual) : std::nullopt;

        EnemyRanges ranges = enemy.ownRanges.value_or(usual);
        const auto drawNumber = [&](const char* name, const char* meaning, float EnemyRanges::* number)
        {
            const Gameplay::EnemyRangeProperty& property =
                *std::ranges::find(Gameplay::EnemyRangeProperties, number, &Gameplay::EnemyRangeProperty::value);
            const bool isAngle = number == &EnemyRanges::sightAngle;
            float value = ranges.*number / property.unit;
            if (!UI::DrawNumberRow(name, value,
                                   UI::NumberLimits{.min = property.min,
                                                    .max = property.max,
                                                    .step = isAngle ? 5.0f : 1.0f,
                                                    .format = isAngle ? "%.0f deg" : "%.1f m"},
                                   meaning))
                return;

            ranges.*number = value * property.unit;
            enemy.ownRanges = ranges;
            isChanged = true;
        };
        const auto drawRadius = [&](RangeKind kind, float EnemyRanges::* number)
        {
            const RangeLook& look = Looks.at(std::to_underlying(kind));
            drawNumber(look.name, look.meaning, number);
        };

        ImGui::BeginDisabled(!hasOwnRanges);
        drawRadius(RangeKind::Sight, &EnemyRanges::sightRadius);
        drawNumber("Sight angle", "360 degrees: it sees to all sides", &EnemyRanges::sightAngle);
        drawRadius(RangeKind::Engine, &EnemyRanges::engineRadius);
        drawRadius(RangeKind::Shot, &EnemyRanges::shotRadius);
        drawRadius(RangeKind::Post, &EnemyRanges::postRadius);
        ImGui::BeginDisabled(enemy.isPursuitEndless);
        drawRadius(RangeKind::Pursuit, &EnemyRanges::pursuitRadius);
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        isChanged |= UI::DrawCheckboxRow("Endless pursuit", enemy.isPursuitEndless, "Follows the player over the whole level");

        return isChanged;
    }
}
