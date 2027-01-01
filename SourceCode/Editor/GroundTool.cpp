#include "Editor/GroundTool.h"

#include "Editor/LevelPainter.h"
#include "Input/Key.h"
#include "World/PaintedGround.h"

#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace SmallCaliber::Editor
{
    namespace
    {
        // In meters.
        constexpr float MinRadius = 0.5f;
        constexpr float MaxRadius = 25.0f;

        struct MaterialText
        {
            GroundMaterial material;
            const char* name;
            ImU32 color;
        };

        constexpr std::array Materials{MaterialText{GroundMaterial::Meadow, "Meadow", IM_COL32(140, 255, 110, 255)},
                                       MaterialText{GroundMaterial::Dirt, "Dirt", IM_COL32(222, 160, 110, 255)},
                                       MaterialText{GroundMaterial::Sand, "Sand", IM_COL32(255, 228, 140, 255)},
                                       MaterialText{GroundMaterial::Stubble, "Stubble", IM_COL32(255, 196, 70, 255)}};

        void Extend(std::optional<GroundArea>& area, const std::optional<GroundArea>& other)
        {
            if (other.has_value())
                area = area.has_value() ? Unite(*area, *other) : *other;
        }

        void DrawBrush(const LevelPainter& painter, BrushShape shape, glm::vec2 place, float radius, ImU32 color, float width)
        {
            if (shape == BrushShape::Round)
            {
                painter.DrawOutline(CreateEllipse(place, glm::vec2(radius), 0.0f), color, width);
                return;
            }

            painter.DrawOutline(
                std::array{PutOnGround(place + glm::vec2(-radius, -radius)), PutOnGround(place + glm::vec2(radius, -radius)),
                           PutOnGround(place + glm::vec2(radius, radius)), PutOnGround(place + glm::vec2(-radius, radius))},
                color, width);
        }
    }

    void GroundTool::Reset() noexcept
    {
        if (!m_stroke.has_value())
            return;

        m_stroke.reset();
        Extend(m_changedArea, std::exchange(m_shownArea, std::nullopt));
    }

    bool GroundTool::Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                            LevelHistory& history, const Gameplay::GameSession& session)
    {
        constexpr float Growth = 1.1f; // Of one step of the wheel

        if (m_cancelPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Escape)))
        {
            const bool wasPainting = IsChanging();
            Reset();

            return wasPainting;
        }

        m_isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        const glm::vec2 lastPlace = m_mouseOnGround;
        if (ImGui::IsMousePosValid())
            m_mouseOnGround = FindMouseOnGround(camera, aspectRatio);

        if (m_stroke.has_value())
        {
            if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
                Commit(history);
            else if (m_mouseOnGround != lastPlace)
                Extend(m_changedArea, m_stroke->Add(lastPlace, m_mouseOnGround));
        }
        else if (m_isMouseOverLevel)
        {
            if (IsUsingWheel())
                m_brush.radius =
                    std::clamp(m_brush.radius * std::pow(Growth, ImGui::GetIO().MouseWheel), MinRadius, MaxRadius);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            {
                m_stroke.emplace(history.GetLevel().paintedGround, session.GetGround().GetSize(), m_brush);
                Extend(m_changedArea, m_stroke->Add(m_mouseOnGround, m_mouseOnGround));
            }
        }

        return true;
    }

    bool GroundTool::IsChanging() const noexcept
    {
        return m_stroke.has_value();
    }

    bool GroundTool::IsUsingWheel() noexcept
    {
        return !ImGui::GetIO().KeyCtrl;
    }

    std::expected<void, std::string> GroundTool::ShowChange(const Gameplay::Level& level, Renderer::RenderSystem& renderSystem,
                                                            Gameplay::GameSession& session)
    {
        if (!m_changedArea.has_value())
            return {};

        const GroundArea area = *std::exchange(m_changedArea, std::nullopt);
        const Renderer::ImageData* paint = level.paintedGround.get();
        if (m_stroke.has_value())
        {
            paint = &m_stroke->GetImage();
            Extend(m_shownArea, area);
        }

        return session.RepaintGround(renderSystem, level, paint, area.lowest, area.highest);
    }

    void GroundTool::Commit(LevelHistory& history)
    {
        const World::PaintedGround& before = history.GetLevel().paintedGround;
        World::PaintedGround paint = World::CreatePaintedGround(m_stroke->GetImage());
        m_stroke.reset();
        m_shownArea.reset();
        if (paint == nullptr || (before != nullptr && *paint == *before)) // Sand on sand
            return;

        Gameplay::Level level = history.GetLevel();
        level.paintedGround = std::move(paint);
        history.Add(std::move(level), {}, {});
    }

    void GroundTool::Draw(const Renderer::Camera& camera, float aspectRatio)
    {
        constexpr float InnerWidth = 0.07f;
        constexpr float MinInnerRadius = 0.1f;

        if (m_isMouseOverLevel || IsChanging())
        {
            const LevelPainter painter(camera, aspectRatio);
            const ImU32 color = std::ranges::find(Materials, m_brush.material, &MaterialText::material)->color;
            DrawBrush(painter, m_brush.shape, m_mouseOnGround, m_brush.radius, color, PlaceMarkWidth);

            // Inside of it the paint is as thick as it can be.
            const float innerRadius = m_brush.radius * (1.0f - static_cast<float>(m_brush.softnessInPercent) / 100.0f);
            if (m_brush.softnessInPercent > 0 && innerRadius > MinInnerRadius)
                DrawBrush(painter, m_brush.shape, m_mouseOnGround, innerRadius, color, InnerWidth);
        }
        DrawWindow();
        LevelPainter::DrawHint(IsChanging() ? "Release: done   Esc: give it up"
                                            : "Drag: paint   Wheel: size   Ctrl+Wheel: zoom   Ctrl+Z: undo   Esc: stop");
    }

    void GroundTool::DrawWindow()
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(
            ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - fontSize, viewport->WorkPos.y + fontSize * 0.5f),
            ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSizeConstraints(ImVec2(fontSize * 18.0f, 0.0f), ImVec2(fontSize * 18.0f, viewport->WorkSize.y));
        if (ImGui::Begin("Ground", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            ImGui::BeginDisabled(IsChanging());
            ImGui::SeparatorText("Paint");
            for (std::size_t index = 0; index < Materials.size(); ++index)
            {
                if (index > 0)
                    ImGui::SameLine();
                if (DrawChoice(Materials[index].name, m_brush.material == Materials[index].material))
                    m_brush.material = Materials[index].material;
            }
            ImGui::TextWrapped(
                "Roads and water stay on top. Meadow takes everything else away. Stubble is a field after the harvest.");

            ImGui::SeparatorText("Brush");
            if (DrawChoice("Round", m_brush.shape == BrushShape::Round))
                m_brush.shape = BrushShape::Round;
            ImGui::SameLine();
            if (DrawChoice("Square", m_brush.shape == BrushShape::Square))
                m_brush.shape = BrushShape::Square;
            ImGui::PushItemWidth(fontSize * 11.0f);
            ImGui::DragFloat("Radius", &m_brush.radius, 0.05f, MinRadius, MaxRadius, "%.1f m", ImGuiSliderFlags_AlwaysClamp);
            ImGui::DragInt("Softness", &m_brush.softnessInPercent, 1.0f, 0, 100, "%d %%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::PopItemWidth();
            ImGui::EndDisabled();
        }
        ImGui::End();
    }
}
