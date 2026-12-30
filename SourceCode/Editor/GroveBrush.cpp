#include "Editor/GroveBrush.h"

#include "Editor/GroveChanges.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Editor
{
    namespace
    {
        // In meters.
        constexpr float MinRadius = 1.0f;
        constexpr float MaxRadius = 40.0f;
    }

    void GroveBrush::Choose(Gameplay::GroveKind kind)
    {
        Stop();
        m_kind = kind;
    }

    void GroveBrush::Vary()
    {
        m_seed = std::clamp(static_cast<int>(m_random.Generate(1.0f, static_cast<float>(Gameplay::MaxGroveSeed))), 1,
                            Gameplay::MaxGroveSeed);
    }

    void GroveBrush::ChangeSize(float steps) noexcept
    {
        constexpr float Growth = 1.1f; // Of one step

        m_radius = std::clamp(m_radius * std::pow(Growth, steps), MinRadius, MaxRadius);
    }

    bool GroveBrush::IsDrawing() const noexcept
    {
        return m_start.has_value();
    }

    void GroveBrush::Stop() noexcept
    {
        m_start.reset();
    }

    void GroveBrush::Update(glm::vec2 place, LevelHistory& history)
    {
        m_place = place;
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            m_start = place;
        if (!m_start.has_value() || ImGui::IsMouseDown(ImGuiMouseButton_Left))
            return;

        const Gameplay::Grove grove = CreateGrove();
        Stop();
        if (!m_isAnythingGrowing)
            return;

        history.Add(AddGrove(history.GetLevel(), grove), {}, {});
        if (m_isSeedRandom)
            Vary();
    }

    void GroveBrush::AddPreview(const Gameplay::Level& level, const Gameplay::GameSession& session, Renderer::Scene& scene)
    {
        const Gameplay::Level grown = GrowNewGrove(level, CreateGrove(), session.GetGround());
        m_isAnythingGrowing = !grown.plants.empty() || !grown.props.empty();
        if (m_isAnythingGrowing)
            session.AddPreview(grown, session.GetGround(), scene);
    }

    void GroveBrush::DrawMark(const LevelPainter& painter) const
    {
        constexpr ImU32 EmptyColor = IM_COL32(255, 90, 77, 255);

        const Gameplay::Grove grove = CreateGrove();
        painter.DrawOutline(CreateEllipse(grove.place, grove.radii, glm::radians(grove.headingInDegrees)),
                            m_isAnythingGrowing ? PlaceMarkColor : EmptyColor, PlaceMarkWidth);
    }

    void GroveBrush::DrawNumbers()
    {
        ImGui::DragFloat("Radius", &m_radius, 0.1f, MinRadius, MaxRadius, "%.1f m", ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragInt("Density", &m_densityInPercent, 1.0f, Gameplay::MinGroveDensity, Gameplay::MaxGroveDensity, "%d %%",
                       ImGuiSliderFlags_AlwaysClamp);
        ImGui::DragInt("Variant", &m_seed, 0.1f, 1, Gameplay::MaxGroveSeed, "%d", ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("Another number puts the plants at other places");
        ImGui::Checkbox("Random Variant", &m_isSeedRandom);
        ImGui::SetItemTooltip("Every grove gets another one");
    }

    Gameplay::Grove GroveBrush::CreateGrove() const
    {
        constexpr float MinWay = 1.0f; // A hand is never quite still during a click

        const glm::vec2 start = m_start.value_or(m_place);
        const bool isPulled = glm::distance(start, m_place) >= MinWay;
        Gameplay::Grove grove = CreateGroveStroke(start, isPulled ? m_place : start, m_radius);
        grove.kind = m_kind;
        grove.densityInPercent = m_densityInPercent;
        grove.seed = m_seed;

        return grove;
    }
}
