#include "Editor/RangeView.h"

#include "Editor/RouteChanges.h"
#include "Gameplay/LevelItems.h"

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
            ImU32 color = 0;
        };

        constexpr std::array Looks{
            RangeLook{.name = "Sees the player", .color = IM_COL32(255, 235, 90, 255)},
            RangeLook{.name = "Hears an engine", .color = IM_COL32(255, 150, 50, 255)},
            RangeLook{.name = "Hears a shot", .color = IM_COL32(90, 190, 255, 255)},
            RangeLook{.name = "Post: looks after a noise", .color = IM_COL32(120, 255, 130, 255)},
            RangeLook{.name = "Pursuit: chases the player", .color = IM_COL32(255, 100, 220, 255)},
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

        float FindDistance(std::span<const glm::vec2> line, glm::vec2 place)
        {
            float distance = glm::distance(line.front(), place);
            for (std::size_t index = 1; index < line.size(); ++index)
            {
                const glm::vec2 way = line[index] - line[index - 1];
                const float squaredLength = glm::dot(way, way);
                if (squaredLength == 0.0f)
                    continue;

                const float share = glm::clamp(glm::dot(place - line[index - 1], way) / squaredLength, 0.0f, 1.0f);
                distance = std::min(distance, glm::distance(line[index - 1] + way * share, place));
            }

            return distance;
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
                if (FindDistance(line, start) >= radius - Tolerance && FindDistance(line, end) >= radius - Tolerance)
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

            const std::vector<glm::vec2> post = CollectPost(enemy);
            if (isVisible(RangeKind::Post) && ranges.postRadius > 0.0f)
                DrawBorderAround(painter, post, ranges.postRadius, Looks.at(std::to_underlying(RangeKind::Post)).color);
            if (isVisible(RangeKind::Pursuit) && ranges.pursuitRadius > 0.0f && !enemy.isPursuitEndless)
                DrawBorderAround(painter, post, ranges.pursuitRadius, Looks.at(std::to_underlying(RangeKind::Pursuit)).color);
        }
    }

    const char* RangeView::GetBarLabel() noexcept
    {
        return "Ranges";
    }

    void RangeView::DrawInBar()
    {
        constexpr const char* PopupName = "Ranges of the enemies";

        if (ImGui::Button(GetBarLabel()))
            ImGui::OpenPopup(PopupName);
        ImGui::SetItemTooltip("Circles around the enemies: how far they see, hear and drive");

        if (!ImGui::BeginPopup(PopupName))
            return;

        for (std::size_t index = 0; index < Looks.size(); ++index)
        {
            ImGui::PushStyleColor(ImGuiCol_CheckMark, Looks.at(index).color);
            ImGui::PushStyleColor(ImGuiCol_Text, Looks.at(index).color);
            ImGui::Checkbox(Looks.at(index).name, &m_areVisible.at(index));
            ImGui::PopStyleColor(2);
        }
        ImGui::Separator();
        if (ImGui::RadioButton("Selected enemies", m_owner == Owner::Selected))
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

    std::vector<glm::vec2> CollectPost(const EnemyPlace& enemy)
    {
        switch (enemy.order)
        {
            case Gameplay::EnemyOrder::Stand:
                break;
            case Gameplay::EnemyOrder::Patrol:
                return CollectRoutePoints(enemy);
            case Gameplay::EnemyOrder::DriveTo:
                return {enemy.route.back()};
        }

        return {enemy.place};
    }

    bool DrawRangeFields(EnemyPlace& enemy, UsualRanges usualRanges)
    {
        // In the order of Gameplay::EnemyRangeProperties.
        struct Field
        {
            const char* name;
            const char* format;
        };

        constexpr std::array Fields{
            Field{"Sight", "%.1f m"},      Field{"Sight Angle", "%.0f deg"}, Field{"Hears Engine", "%.1f m"},
            Field{"Hears Shot", "%.1f m"}, Field{"Post", "%.1f m"},          Field{"Pursuit", "%.1f m"},
        };
        static_assert(Fields.size() == Gameplay::EnemyRangeProperties.size());

        ImGui::SeparatorText("Ranges");
        const EnemyRanges& usual = usualRanges[std::to_underlying(enemy.kind)];
        bool hasOwnRanges = enemy.ownRanges.has_value();
        bool isChanged = ImGui::Checkbox("Own Ranges", &hasOwnRanges);
        ImGui::SetItemTooltip("Otherwise the enemy has the numbers of its kind, see the window Tanks");
        if (isChanged)
            enemy.ownRanges = hasOwnRanges ? std::optional(usual) : std::nullopt;

        EnemyRanges ranges = enemy.ownRanges.value_or(usual);
        ImGui::BeginDisabled(!hasOwnRanges);
        for (std::size_t index = 0; index < Fields.size(); ++index)
        {
            const Gameplay::EnemyRangeProperty& property = Gameplay::EnemyRangeProperties.at(index);
            const bool isPursuit = property.value == &EnemyRanges::pursuitRadius;
            ImGui::BeginDisabled(isPursuit && enemy.isPursuitEndless);
            float value = ranges.*property.value / property.unit;
            if (ImGui::DragFloat(Fields.at(index).name, &value, 0.1f, property.min, property.max, Fields.at(index).format,
                                 ImGuiSliderFlags_AlwaysClamp))
            {
                ranges.*property.value = value * property.unit;
                enemy.ownRanges = ranges;
                isChanged = true;
            }
            ImGui::EndDisabled();
        }
        ImGui::EndDisabled();
        isChanged |= ImGui::Checkbox("Endless Pursuit", &enemy.isPursuitEndless);
        ImGui::SetItemTooltip("Chases the player over the whole level");

        return isChanged;
    }
}
