#include "Editor/GroundTool.h"

#include "Editor/Inspector.h"
#include "Editor/LevelPainter.h"
#include "Editor/Tiles.h"
#include "Input/Key.h"
#include "UI/PropertyRows.h"
#include "World/PaintedGround.h"

#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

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
            GroundPicture picture;
        };

        constexpr std::array Materials{
            MaterialText{GroundMaterial::Meadow, "Meadow", IM_COL32(140, 255, 110, 255), GroundPicture::Meadow},
            MaterialText{GroundMaterial::Dirt, "Dirt", IM_COL32(222, 160, 110, 255), GroundPicture::Dirt},
            MaterialText{GroundMaterial::Sand, "Sand", IM_COL32(255, 228, 140, 255), GroundPicture::Sand},
            MaterialText{GroundMaterial::Stubble, "Stubble", IM_COL32(255, 196, 70, 255), GroundPicture::Stubble}};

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
        Stop();
        m_isBrushTaken = false;
    }

    void GroundTool::Stop() noexcept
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

        const bool isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Input::Key::Escape)) || IsRightClicked();
        if (!m_isBrushTaken)
            return false;
        if (isCancelPressed)
        {
            if (IsChanging())
                Stop();
            else
                Reset();

            return true;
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

    bool GroundTool::IsUsingWheel() const noexcept
    {
        return m_isBrushTaken && !ImGui::GetIO().KeyCtrl;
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

        if (!m_isBrushTaken)
            return;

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
        DrawInspector();
    }

    void GroundTool::DrawTiles(const GroundPictures& pictures, float height)
    {
        std::vector<Tile> tiles;
        for (const MaterialText& material : Materials)
            tiles.push_back(Tile{.name = material.name,
                                 .picture = pictures.Find(material.picture),
                                 .isChosen = m_isBrushTaken && m_brush.material == material.material});

        ImGui::BeginDisabled(IsChanging());
        ImGui::BeginChild("Tiles", ImVec2(0.0f, height));
        const int pressed = Editor::DrawTiles(tiles);
        ImGui::EndChild();
        ImGui::EndDisabled();
        if (pressed < 0)
            return;

        m_isBrushTaken = !tiles[static_cast<std::size_t>(pressed)].isChosen; // The second click lets go of it
        m_brush.material = Materials.at(static_cast<std::size_t>(pressed)).material;
    }

    void GroundTool::DrawInspector()
    {
        using UI::DrawNumberRow;
        using UI::NumberLimits;

        constexpr NumberLimits ShareLimits{.min = 0.0f, .max = 100.0f, .step = 5.0f, .format = "%d %%"};

        // The brush is read in every frame, so nobody has to know what was changed.
        if (BeginInspector(std::ranges::find(Materials, m_brush.material, &MaterialText::material)->name,
                           "Brush for the ground"))
        {
            ImGui::BeginDisabled(IsChanging());
            if (BeginSection("Brush"))
            {
                UI::DrawRowName("Shape");
                if (DrawChoice("Round", m_brush.shape == BrushShape::Round))
                    m_brush.shape = BrushShape::Round;
                ImGui::SameLine();
                if (DrawChoice("Square", m_brush.shape == BrushShape::Square))
                    m_brush.shape = BrushShape::Square;
                static_cast<void>(
                    DrawNumberRow("Radius", m_brush.radius,
                                  NumberLimits{.min = MinRadius, .max = MaxRadius, .step = 0.5f, .format = "%.1f m"}));
                static_cast<void>(DrawNumberRow("Soft edge", m_brush.softnessInPercent, ShareLimits,
                                                "How much of the radius becomes thinner. At 0 the edge is sharp"));
                static_cast<void>(DrawNumberRow("Uneven edge", m_brush.unevennessInPercent, ShareLimits,
                                                "Makes the edge run in and out, as in nature. At 0 the shape is clean"));
            }
            ImGui::TextWrapped("Paint covers patches and roads, so Meadow wipes them away. Only water stays on top.");
            ImGui::EndDisabled();
            DrawKeys("Drag: paint\nWheel: radius\nCtrl + wheel: zoom\nRight click or Esc: let go of the brush");
        }
        EndInspector();
    }
}
