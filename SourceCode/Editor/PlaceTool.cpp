#include "Editor/PlaceTool.h"

#include "Editor/CurveChanges.h"
#include "Editor/Inspector.h"
#include "Editor/Tiles.h"
#include "Input/Key.h"
#include "UI/PropertyRows.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::FenceRow;
    using Gameplay::ItemPlace;
    using Gameplay::Level;

    namespace
    {
        constexpr float TurnStepInDegrees = 15.0f;

        float WrapDegrees(float angle)
        {
            return angle - std::floor(angle / 360.0f) * 360.0f;
        }
    }

    void PlaceTool::Reset() noexcept
    {
        Stop();
        m_kind.reset();
    }

    void PlaceTool::Stop() noexcept
    {
        m_fenceStart.reset();
        m_brush.Stop();
    }

    bool PlaceTool::Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                           LevelHistory& history)
    {
        using Input::Key;

        const auto isHeld = [&devices](Key key, Key otherKey)
        { return devices.keyboard.IsKeyHeld(key) || devices.keyboard.IsKeyHeld(otherKey); };
        const bool isShiftHeld = isHeld(Key::LeftShift, Key::RightShift);
        const bool isControlHeld = isHeld(Key::LeftControl, Key::RightControl);
        const bool isTurnPressed = m_turnPress.Update(devices.keyboard.IsKeyHeld(Key::R)) && !isControlHeld;
        const bool isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Key::Escape)) || IsRightClicked();
        if (!m_kind.has_value())
            return false;

        if (isCancelPressed)
        {
            if (m_fenceStart.has_value() || m_brush.IsDrawing())
                Stop();
            else
                m_kind.reset();
        }

        m_isShiftHeld = isShiftHeld;
        m_isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        if (!m_kind.has_value() || !m_isMouseOverLevel)
            return true;

        m_mouseOnGround = FindMouseOnGround(camera, aspectRatio);
        if (IsBrushUsed())
        {
            if (isTurnPressed)
                m_brush.Vary();
            if (IsUsingWheel())
                m_brush.ChangeSize(ImGui::GetIO().MouseWheel);
            m_brush.Update(m_mouseOnGround, history);
            return true;
        }

        if (isTurnPressed)
            m_headingInDegrees = WrapDegrees(m_headingInDegrees + (isShiftHeld ? -TurnStepInDegrees : TurnStepInDegrees));
        if (IsUsingWheel())
            m_headingInDegrees = WrapDegrees(m_headingInDegrees + ImGui::GetIO().MouseWheel * TurnStepInDegrees);

        m_place = FindPlace(history.GetLevel());
        LayBridge(history.GetLevel());
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            Click(history);

        return true;
    }

    bool PlaceTool::IsUsingWheel() const noexcept
    {
        return m_kind.has_value() && !IsFence(*m_kind) && !ImGui::GetIO().KeyCtrl;
    }

    void PlaceTool::AddPreview(const Level& level, const Gameplay::GameSession& session, Renderer::Scene& scene)
    {
        if (IsBrushUsed())
        {
            if (m_isMouseOverLevel)
                m_brush.AddPreview(level, session, scene);
            return;
        }

        if (const std::optional<Level> preview = CreatePreview(); preview.has_value())
            m_previewBounds = session.AddPreview(*preview, session.GetGround(), scene);
    }

    void PlaceTool::Draw(const Renderer::Camera& camera, float aspectRatio, const Level& level)
    {
        constexpr float PostRadius = 0.4f; // In meters

        if (!m_kind.has_value())
            return;

        const LevelPainter painter(camera, aspectRatio);
        if (m_isMouseOverLevel)
        {
            if (IsBrushUsed())
                m_brush.DrawMark(painter);
            else if (IsFence(*m_kind))
                painter.DrawOutline(CreateEllipse(m_fenceStart.value_or(m_place), glm::vec2(PostRadius), 0.0f), PlaceMarkColor,
                                    PlaceMarkWidth);
            else
            {
                // The box lies along the axes and grows when the thing turns. The ring should not.
                const float heading = glm::radians(m_headingInDegrees);
                const float growth = std::abs(std::sin(heading)) + std::abs(std::cos(heading));
                const glm::vec3 size = (m_previewBounds.highest - m_previewBounds.lowest) / growth;
                painter.DrawOutline(CreateEllipse(m_place, glm::vec2(std::max(size.x, size.z) * 0.5f), 0.0f), PlaceMarkColor,
                                    PlaceMarkWidth);
            }
            if (IsBridge(*m_kind) && !m_isBridgeLaid && !level.streams.empty())
            {
                const ImVec2 mouse = ImGui::GetIO().MousePos;
                const float distance = ImGui::GetFontSize() * 1.5f;
                LevelPainter::DrawText(ImVec2(mouse.x + distance, mouse.y + distance), "Move it to the water");
            }
        }
        DrawInspector();
    }

    void PlaceTool::Choose(const ThingKind& kind)
    {
        Stop();
        m_kind = kind;
        if (const Gameplay::GroveKind* const grove = std::get_if<Gameplay::GroveKind>(&kind); grove != nullptr)
        {
            m_brush.Choose(*grove);
            return;
        }

        m_headingInDegrees = 0.0f;
        m_scale = 1.0f;
        m_isHeadingRandom = IsNatural(kind);
        m_isSizeRandom = IsNatural(kind);
        Vary();
    }

    bool PlaceTool::IsBrushUsed() const noexcept
    {
        return m_kind.has_value() && std::holds_alternative<Gameplay::GroveKind>(*m_kind);
    }

    void PlaceTool::Vary()
    {
        constexpr float MaxVariation = 0.1f;

        if (m_isHeadingRandom)
            m_headingInDegrees = m_random.Generate(0.0f, 360.0f);
        m_sizeVariation = m_isSizeRandom ? m_random.Generate(1.0f - MaxVariation, 1.0f + MaxVariation) : 1.0f;
    }

    void PlaceTool::LayBridge(const Level& level)
    {
        constexpr float Reach = 4.0f; // From the water to the mouse, in meters

        m_isBridgeLaid = false;
        if (!IsBridge(*m_kind) || m_isShiftHeld)
            return;

        float shortest = std::numeric_limits<float>::max();
        for (const CurveID id : CollectCurves(level))
        {
            const Curve stream = GetCurve(level, id);
            if (stream.kind == CurveKind::Road || stream.width > MaxBridgedWidth)
                continue;

            const float distance = glm::distance(FindNearestPlace(stream.points, m_mouseOnGround).place, m_mouseOnGround);
            if (distance > stream.width * 0.5f + Reach || distance >= shortest)
                continue;

            const BridgePlace found = FindCrossing(level, stream, m_mouseOnGround);
            shortest = distance;
            m_place = found.place;
            m_headingInDegrees = std::fmod(found.headingInDegrees + 360.0f, 360.0f);
            m_isBridgeLaid = true;
        }
    }

    glm::vec2 PlaceTool::FindPlace(const Level& level) const
    {
        constexpr float PostReach = 0.8f;

        if (IsFence(*m_kind))
            if (const std::optional<glm::vec2> post = FindFencePost(level, m_mouseOnGround, PostReach); post.has_value())
                return *post;

        return m_gridStep > 0.0f ? glm::round(m_mouseOnGround / m_gridStep) * m_gridStep : m_mouseOnGround;
    }

    void PlaceTool::Click(LevelHistory& history)
    {
        if (!IsFence(*m_kind))
        {
            history.Add(AddThing(history.GetLevel(), *m_kind,
                                 ItemPlace{.place = m_place,
                                           .headingInDegrees = m_headingInDegrees,
                                           .scale = HasSizes(*m_kind) ? m_scale * m_sizeVariation : 1.0f}),
                        {}, {});
            Vary();
            return;
        }

        if (!m_fenceStart.has_value())
        {
            m_fenceStart = m_place;
            return;
        }

        // On the last post there is no section to be seen, and the fence ends.
        const std::optional<Level> preview = CreatePreview();
        if (!preview.has_value())
        {
            Stop();
            return;
        }

        Level level = AddFence(history.GetLevel(), preview->fences.front());
        m_fenceStart = FindFenceEnd(level.fences.back()); // The next row goes on from here
        history.Add(std::move(level), {}, {});
    }

    std::optional<Level> PlaceTool::CreatePreview() const
    {
        if (!m_kind.has_value() || !m_isMouseOverLevel)
            return std::nullopt;

        if (m_fenceStart.has_value())
        {
            if (glm::distance(*m_fenceStart, m_place) < Gameplay::FenceSectionLength * 0.5f)
                return std::nullopt;

            Level level;
            level.fences.push_back(CreateFenceRow(std::get<Gameplay::PropKind>(*m_kind), *m_fenceStart, m_place,
                                                  m_isShiftHeld ? std::optional(TurnStepInDegrees) : std::nullopt));

            return level;
        }

        return AddThing(Level{}, *m_kind,
                        ItemPlace{.place = m_place,
                                  .headingInDegrees = m_headingInDegrees,
                                  .scale = HasSizes(*m_kind) ? m_scale * m_sizeVariation : 1.0f});
    }

    float PlaceTool::CalculateThingsHeight() const
    {
        constexpr int MaxRowCount = 2; // More of them are scrolled

        const ImGuiStyle& style = ImGui::GetStyle();
        const float width = ImGui::GetMainViewport()->WorkSize.x - style.WindowPadding.x * 2.0f - style.ScrollbarSize;
        std::vector<Tile> tiles;
        for (const ThingKind& kind : GetThingGroups()[m_group].kinds)
            tiles.push_back(Tile{.name = CreateShownName(GetThingName(kind)), .picture = {}});

        return CalculateTilesHeight(std::min(CountTileRows(tiles, width), MaxRowCount));
    }

    void PlaceTool::DrawCatalog(const CatalogPictures& pictures, float height)
    {
        const std::vector<ThingGroup>& groups = GetThingGroups();
        std::size_t firstThing = 0;
        for (std::size_t index = 0; index < m_group; ++index)
            firstThing += groups[index].kinds.size();

        const std::vector<ThingKind>& kinds = groups[m_group].kinds;
        std::vector<Tile> tiles;
        for (std::size_t index = 0; index < kinds.size(); ++index)
        {
            const CatalogPictures::Part part = pictures.FindPart(firstThing + index);
            tiles.push_back(Tile{.name = CreateShownName(GetThingName(kinds[index])),
                                 .picture = {.texture = pictures.GetTexture(), .start = part.start, .end = part.end},
                                 .isChosen = m_kind == kinds[index]});
        }
        if (ImGui::BeginChild("Things", ImVec2(0.0f, height)))
            if (const int pressed = DrawTiles(tiles); pressed >= 0)
            {
                const ThingKind& kind = kinds[static_cast<std::size_t>(pressed)];
                if (m_kind == kind)
                    Reset(); // The second click lets go of it
                else
                    Choose(kind);
            }
        ImGui::EndChild();

        // Below the things, so the groups stay under the mouse when another one needs more rows.
        for (std::size_t index = 0; index < groups.size(); ++index)
        {
            if (index > 0)
                ImGui::SameLine();
            if (DrawChoice(std::string(groups[index].name).c_str(), index == m_group))
                m_group = index;
        }
    }

    void PlaceTool::DrawInspector()
    {
        if (BeginInspector(CreateShownName(GetThingName(*m_kind)), "Hangs at the mouse"))
        {
            if (IsBrushUsed())
            {
                if (BeginSection("Brush"))
                    m_brush.DrawNumbers();
                DrawKeys(
                    "Click: round grove\nDrag: long grove\nWheel: radius\nR: another variant\nRight click or Esc: let go");
            }
            else
            {
                if (BeginSection("Placing"))
                    DrawThingNumbers();
                if (IsFence(*m_kind))
                    DrawKeys("Click: next post\nShift: angles by 15 degrees\nClick on the last post: end of the fence\n"
                             "Right click or Esc: end of the fence, then let go");
                else if (IsBridge(*m_kind))
                    DrawKeys("Click: place it\nNear water it finds the middle and the direction by itself, Shift turns that "
                             "off\nRight click or Esc: let go");
                else
                    DrawKeys("Click: place it\nWheel or R: turn\nCtrl + wheel: zoom\nRight click or Esc: let go");
            }
        }
        EndInspector();
    }

    void PlaceTool::DrawThingNumbers()
    {
        struct Grid
        {
            const char* label;
            float step;
        };

        constexpr std::array Grids{Grid{"Off", 0.0f}, Grid{"1 m", 1.0f}, Grid{"2 m", 2.0f}};

        if (!IsFence(*m_kind))
        {
            static_cast<void>(UI::DrawNumberRow(
                "Rotation Y", m_headingInDegrees,
                UI::NumberLimits{.min = 0.0f, .max = 360.0f, .step = TurnStepInDegrees, .format = "%.0f deg"}));
            if (UI::DrawCheckboxRow("Random rotation", m_isHeadingRandom))
                Vary();
        }
        if (HasSizes(*m_kind))
        {
            static_cast<void>(UI::DrawNumberRow(
                "Scale", m_scale,
                UI::NumberLimits{.min = Gameplay::MinThingScale, .max = 3.0f, .step = 0.05f, .format = "%.2f"}));
            if (UI::DrawCheckboxRow("Random scale", m_isSizeRandom, "Up to 10 % more or less"))
                Vary();
        }

        UI::DrawRowName("Grid", "Things stand only at whole meters");
        for (const Grid& grid : Grids)
        {
            if (grid.step > 0.0f)
                ImGui::SameLine();
            if (DrawChoice(grid.label, m_gridStep == grid.step))
                m_gridStep = grid.step;
        }
    }
}
