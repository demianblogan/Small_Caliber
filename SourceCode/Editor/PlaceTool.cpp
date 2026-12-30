#include "Editor/PlaceTool.h"

#include "Input/Key.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <string_view>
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
        const bool isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Key::Escape));
        if (isCancelPressed)
        {
            if (!m_kind.has_value())
                return false;

            if (m_fenceStart.has_value() || m_brush.IsDrawing())
                Stop();
            else
                m_kind.reset();
        }

        m_isAngleSnapped = isShiftHeld;
        m_isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        if (!m_kind.has_value() || !m_isMouseOverLevel)
            return true;

        const glm::vec3 point = Renderer::FindPointAtHeight(camera, aspectRatio, FindMouse(), 0.0f);
        m_mouseOnGround = glm::vec2(point.x, point.z);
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

    void PlaceTool::Draw(const Renderer::Camera& camera, float aspectRatio, const CatalogPictures& pictures)
    {
        constexpr float PostRadius = 0.4f; // In meters

        const LevelPainter painter(camera, aspectRatio);
        if (m_kind.has_value() && m_isMouseOverLevel)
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
        }

        const float height = DrawCatalog(pictures);
        if (m_kind.has_value())
            DrawWindow();

        LevelPainter::DrawHint(GetHint(), height);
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
        m_sizeInPercent = 100.0f;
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
                                           .scale = HasSizes(*m_kind) ? m_sizeInPercent / 100.0f * m_sizeVariation : 1.0f}),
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
                                                  m_isAngleSnapped ? std::optional(TurnStepInDegrees) : std::nullopt));

            return level;
        }

        return AddThing(Level{}, *m_kind,
                        ItemPlace{.place = m_place,
                                  .headingInDegrees = m_headingInDegrees,
                                  .scale = HasSizes(*m_kind) ? m_sizeInPercent / 100.0f * m_sizeVariation : 1.0f});
    }

    float PlaceTool::DrawCatalog(const CatalogPictures& pictures)
    {
        constexpr float PictureSize = 5.0f; // In heights of the text

        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float fontSize = ImGui::GetFontSize();
        const std::vector<ThingGroup>& groups = GetThingGroups();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                                       viewport->WorkPos.y + viewport->WorkSize.y - fontSize * 0.5f),
                                ImGuiCond_Always, ImVec2(0.5f, 1.0f));

        // As wide as the largest group needs it, so that the tabs do not jump when another one is opened.
        const std::size_t tileCount =
            std::ranges::max(groups, {}, [](const ThingGroup& group) { return group.kinds.size(); }).kinds.size();
        const ImGuiStyle& style = ImGui::GetStyle();
        const float tileWidth = fontSize * PictureSize + style.FramePadding.x * 2.0f + style.ItemSpacing.x;
        const float width = static_cast<float>(tileCount) * tileWidth - style.ItemSpacing.x + style.WindowPadding.x * 2.0f;
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(viewport->WorkSize.x, viewport->WorkSize.y));
        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                           ImGuiWindowFlags_NoFocusOnAppearing;
        float height = 0.0f;
        if (ImGui::Begin("Catalog", nullptr, Flags))
        {
            for (std::size_t index = 0; index < groups.size(); ++index)
            {
                if (index > 0)
                    ImGui::SameLine();
                if (DrawChoice(std::string(groups[index].name).c_str(), index == m_group))
                    m_group = index;
            }

            // Some sets have the same name as a tab.
            ImGui::PushID("Things");
            std::size_t thing = 0;
            for (std::size_t index = 0; index < m_group; ++index)
                thing += groups[index].kinds.size();

            const ImVec2 size(fontSize * PictureSize, fontSize * PictureSize);
            for (std::size_t index = 0; index < groups[m_group].kinds.size(); ++index, ++thing)
            {
                const ThingKind& kind = groups[m_group].kinds[index];
                const std::string name(GetThingName(kind));
                const CatalogPictures::Part part = pictures.FindPart(thing);
                if (index > 0)
                    ImGui::SameLine();

                const bool isChosen = m_kind == kind;
                if (isChosen)
                    ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
                ImGui::BeginGroup();
                if (ImGui::ImageButton(name.c_str(), static_cast<ImTextureID>(pictures.GetTexture()), size,
                                       ImVec2(part.start.x, part.start.y), ImVec2(part.end.x, part.end.y)))
                    Choose(kind);
                const float buttonWidth = ImGui::GetItemRectSize().x;
                const float textWidth = ImGui::CalcTextSize(name.c_str()).x;
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max((buttonWidth - textWidth) * 0.5f, 0.0f));
                ImGui::TextUnformatted(name.c_str());
                ImGui::EndGroup();
                if (isChosen)
                    ImGui::PopStyleColor();
            }
            ImGui::PopID();
            height = ImGui::GetWindowHeight() + fontSize * 0.5f;
        }
        ImGui::End();

        return height;
    }

    void PlaceTool::DrawWindow()
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - fontSize, viewport->WorkPos.y + fontSize),
                                ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowSize(ImVec2(fontSize * 20.0f, 0.0f));
        if (ImGui::Begin("Object", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse))
        {
            const std::string_view name = GetThingName(*m_kind);
            ImGui::TextUnformatted(name.data(), name.data() + name.size());
            if (IsBrushUsed())
                m_brush.DrawNumbers();
            else
                DrawThingNumbers();
        }
        ImGui::End();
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
            ImGui::DragFloat("Rotation", &m_headingInDegrees, 1.0f, 0.0f, 360.0f, "%.0f deg", ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::Checkbox("Random Rotation", &m_isHeadingRandom))
                Vary();
        }
        if (HasSizes(*m_kind))
        {
            ImGui::DragFloat("Size", &m_sizeInPercent, 1.0f, Gameplay::MinThingScale * 100.0f, 300.0f, "%.0f %%",
                             ImGuiSliderFlags_AlwaysClamp);
            if (ImGui::Checkbox("Random Size, +-10 %", &m_isSizeRandom))
                Vary();
        }

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Grid");
        for (const Grid& grid : Grids)
        {
            ImGui::SameLine();
            if (DrawChoice(grid.label, m_gridStep == grid.step))
                m_gridStep = grid.step;
        }
    }

    const char* PlaceTool::GetHint() const
    {
        if (!m_kind.has_value())
            return "Choose a thing below   Esc: back to selecting";
        if (IsBrushUsed())
            return m_brush.IsDrawing() ? "Pull: a longer grove   Release: let it grow   Esc: give it up"
                                       : "Click: round grove   Drag: long grove   Wheel: size   R: another variant   "
                                         "Ctrl+Wheel: zoom   Esc: stop";
        if (!IsFence(*m_kind))
            return "Click: place   Wheel or R: turn   Ctrl+Wheel: zoom   Ctrl+Z: undo   Esc: stop";
        if (m_fenceStart.has_value())
            return "Click: go on with the fence   Shift: angles by 15 degrees   Esc or a click on the last post: end the "
                   "fence";

        return "Click: first post of the fence   Wheel: zoom   Ctrl+Z: undo   Esc: stop";
    }
}
