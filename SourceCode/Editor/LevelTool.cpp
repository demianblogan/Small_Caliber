#include "Editor/LevelTool.h"

#include "Editor/LevelChanges.h"
#include "Gameplay/LevelBorder.h"
#include "Gameplay/LevelBuilding.h"
#include "Input/Key.h"
#include "UI/LightControls.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::BorderCorner;
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;

    namespace
    {
        constexpr ImU32 TapeColor = IM_COL32(255, 211, 77, 255);
        constexpr ImU32 OpenColor = IM_COL32(150, 200, 255, 255); // A side without a tape
        constexpr ImU32 ChosenColor = IM_COL32(93, 255, 159, 255);
        constexpr ImU32 MistakeColor = IM_COL32(255, 90, 77, 255);
        constexpr ImU32 PlayerColor = IM_COL32(77, 163, 255, 255);
        constexpr ImU32 EnemyColor = IM_COL32(255, 90, 77, 255);

        // In heights of the text.
        constexpr float LineWidth = 0.2f;
        constexpr float CornerSize = 0.4f;
        constexpr float TankSize = 0.5f;

        struct LightPreset
        {
            const char* name;
            Renderer::SceneLight light;
        };

        // Only where to begin: the designer changes everything afterwards.
        constexpr std::array LightPresets{
            LightPreset{"Sunny Day",
                        {.sun = {.heightInDegrees = 45.0f,
                                 .headingInDegrees = 128.0f,
                                 .color = {1.0f, 0.914f, 0.786f},
                                 .brightness = 4.2f},
                         .sky = {.zenithColor = {0.195f, 0.275f, 0.43f},
                                 .horizonColor = {0.42f, 0.47f, 0.52f},
                                 .groundColor = {0.08f, 0.1f, 0.04f},
                                 .brightness = 1.0f},
                         .clouds = {.shadowStrength = 30}}},
            LightPreset{"Evening",
                        {.sun = {.heightInDegrees = 20.0f,
                                 .headingInDegrees = 255.0f,
                                 .color = {1.0f, 0.6f, 0.32f},
                                 .brightness = 4.5f},
                         .sky = {.zenithColor = {0.16f, 0.19f, 0.36f},
                                 .horizonColor = {0.5f, 0.36f, 0.3f},
                                 .groundColor = {0.08f, 0.075f, 0.04f},
                                 .brightness = 0.9f},
                         .clouds = {.shadowStrength = 20}}},
            LightPreset{"Night",
                        {.sun = {.heightInDegrees = 50.0f,
                                 .headingInDegrees = 40.0f,
                                 .color = {0.55f, 0.7f, 1.0f},
                                 .brightness = 1.6f},
                         .sky = {.zenithColor = {0.07f, 0.11f, 0.23f},
                                 .horizonColor = {0.12f, 0.155f, 0.25f},
                                 .groundColor = {0.025f, 0.035f, 0.035f},
                                 .brightness = 1.0f},
                         .clouds = {.shadowStrength = 20}}},
        };
    }

    void LevelTool::Reset() noexcept
    {
        m_action = Action::None;
        m_chosenCorner.reset();
        m_chosenSide.reset();
        m_heldTank.reset();
        m_newBorder.reset();
        m_newTankPlace.reset();
        m_newLight.reset();
        m_newConditions.reset();
        m_isTitleTyped = false;
        m_mistake.clear();
    }

    void LevelTool::ForgetProblems() noexcept
    {
        m_problems.reset();
        m_shownProblem.reset();
        m_isCameraNeeded = false;
    }

    bool LevelTool::Update(const Input::InputDevices& devices, const Renderer::Camera& camera, float aspectRatio,
                           LevelHistory& history)
    {
        using Input::Key;

        const bool isFree = devices.keyboard.IsKeyHeld(Key::LeftShift) || devices.keyboard.IsKeyHeld(Key::RightShift);
        const bool isCancelPressed = m_cancelPress.Update(devices.keyboard.IsKeyHeld(Key::Escape));
        const bool isDeletePressed = m_deletePress.Update(devices.keyboard.IsKeyHeld(Key::Delete));
        const bool isColorChosen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
        if (isCancelPressed && !isColorChosen) // The window of the color is closed by a click beside it
        {
            const bool isAnythingChosen = m_chosenCorner.has_value() || m_chosenSide.has_value() || IsChanging();
            Reset();

            return isAnythingChosen;
        }

        m_isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        if (ImGui::IsMousePosValid())
            m_mouseOnGround = FindMouseOnGround(camera, aspectRatio);

        if (m_action != Action::None)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                Move(history.GetLevel(), isFree);
            else
                Finish(history);

            return true;
        }

        if (IsChanging()) // In the window
            return true;

        if (isDeletePressed && m_chosenCorner.has_value())
            RemoveChosenCorner(history);
        else if (m_isMouseOverLevel && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            PressButton(LevelPainter(camera, aspectRatio), history.GetLevel());

        return true;
    }

    bool LevelTool::IsChanging() const noexcept
    {
        return m_action != Action::None || m_newBorder.has_value() || m_newLight.has_value() || m_newConditions.has_value() ||
               m_isTitleTyped;
    }

    const std::optional<Renderer::SceneLight>& LevelTool::GetNewLight() const noexcept
    {
        return m_newLight;
    }

    std::optional<glm::vec2> LevelTool::TakeShownPlace() noexcept
    {
        if (!std::exchange(m_isCameraNeeded, false) || !m_problems.has_value() || !m_shownProblem.has_value())
            return std::nullopt;

        return (*m_problems)[*m_shownProblem].place;
    }

    void LevelTool::Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history)
    {
        const LevelPainter painter(camera, aspectRatio);
        DrawBorder(painter, history.GetLevel());
        DrawTanks(painter, history.GetLevel());
        if (m_problems.has_value() && m_shownProblem.has_value())
        {
            constexpr float Radius = 3.0f; // In meters

            const glm::vec2 place = (*m_problems)[*m_shownProblem].place;
            painter.DrawOutline(CreateEllipse(place, glm::vec2(Radius), 0.0f), MistakeColor, LineWidth);
        }
        DrawWindow(history);

        LevelPainter::DrawHint(m_action == Action::None
                                   ? "Drag a corner, a side or a tank: move   Double click on a side: new corner   "
                                     "Del: remove the corner   Esc: stop"
                                   : "Shift: without straight sides   Esc: give it up");
    }

    void LevelTool::PressButton(const LevelPainter& painter, const Level& level)
    {
        Reset();
        m_startOnGround = m_mouseOnGround;
        m_chosenCorner = FindCorner(painter, level.border);
        if (m_chosenCorner.has_value())
        {
            m_action = Action::MovingCorner;
            return;
        }

        m_heldTank = FindTank(painter, level);
        if (m_heldTank.has_value())
        {
            m_action = Action::MovingTank;
            return;
        }

        m_chosenSide = FindSide(painter, level.border);
        if (!m_chosenSide.has_value())
            return;

        m_action = Action::MovingSide;
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        {
            // The new corner can be pulled at once.
            m_newBorder = AddCorner(level.border, *m_chosenSide, m_mouseOnGround);
            m_chosenCorner = *m_chosenSide + 1;
            m_chosenSide.reset();
            m_action = Action::MovingCorner;
        }
    }

    void LevelTool::Move(const Level& level, bool isFree)
    {
        constexpr float AlignReach = 1.0f; // In meters

        // A click alone moves nothing.
        if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            return;

        const glm::vec2 shift = m_mouseOnGround - m_startOnGround;
        switch (m_action)
        {
            case Action::None:
                break;
            case Action::MovingCorner:
            {
                // A corner that is new is not in the level yet.
                const Border& border = GetBorder(level);
                m_newBorder =
                    MoveCorner(border, *m_chosenCorner,
                               isFree ? m_mouseOnGround : AlignCorner(border, *m_chosenCorner, m_mouseOnGround, AlignReach));
                break;
            }
            case Action::MovingSide:
                m_newBorder = MoveSide(level.border, *m_chosenSide, shift);
                break;
            case Action::MovingTank:
                m_newTankPlace = Gameplay::GetItemPlace(level, *m_heldTank).place + shift;
                break;
        }
    }

    void LevelTool::Finish(LevelHistory& history)
    {
        m_action = Action::None;
        if (m_newBorder.has_value())
            CommitBorder(history, *std::exchange(m_newBorder, std::nullopt));
        if (m_newTankPlace.has_value())
        {
            ItemPlace place = Gameplay::GetItemPlace(history.GetLevel(), *m_heldTank);
            place.place = *m_newTankPlace;
            history.Add(SetItemPlace(history.GetLevel(), *m_heldTank, place), {}, {});
        }
        m_newTankPlace.reset();
        m_heldTank.reset();
    }

    void LevelTool::CommitBorder(LevelHistory& history, Border border)
    {
        m_mistake = Gameplay::FindBorderMistake(border).value_or(std::string());
        if (!m_mistake.empty())
        {
            m_chosenCorner.reset(); // A new corner is not there
            m_chosenSide.reset();
            return;
        }

        Level level = history.GetLevel();
        level.border = std::move(border);
        history.Add(std::move(level), {}, {});
    }

    void LevelTool::RemoveChosenCorner(LevelHistory& history)
    {
        CommitBorder(history, RemoveCorner(history.GetLevel().border, *m_chosenCorner));
        m_chosenCorner.reset();
    }

    const Border& LevelTool::GetBorder(const Level& level) const noexcept
    {
        return m_newBorder.has_value() ? *m_newBorder : level.border;
    }

    std::optional<std::size_t> LevelTool::FindCorner(const LevelPainter& painter, const Border& border)
    {
        for (std::size_t corner = 0; corner < border.size(); ++corner)
            if (painter.IsMouseAt(PutOnGround(border[corner].place)))
                return corner;

        return std::nullopt;
    }

    std::optional<std::size_t> LevelTool::FindSide(const LevelPainter& painter, const Border& border) const
    {
        for (std::size_t side = 0; side < border.size(); ++side)
            if (painter.IsMouseAt(PutOnGround(FindPointOnSide(border, side, m_mouseOnGround))))
                return side;

        return std::nullopt;
    }

    std::optional<LevelItem> LevelTool::FindTank(const LevelPainter& painter, const Level& level)
    {
        for (const LevelItem& item : CollectItems(level))
        {
            const bool isTank = item.kind == LevelItem::Kind::Player || item.kind == LevelItem::Kind::Enemy;
            if (isTank && painter.IsMouseAt(PutOnGround(Gameplay::GetItemPlace(level, item).place)))
                return item;
        }

        return std::nullopt;
    }

    void LevelTool::DrawBorder(const LevelPainter& painter, const Level& level) const
    {
        const Border& border = GetBorder(level);
        const std::optional<std::string> mistake =
            m_newBorder.has_value() ? Gameplay::FindBorderMistake(border) : std::nullopt;

        const bool isAnythingHovered = m_isMouseOverLevel && m_action == Action::None;
        const std::optional<std::size_t> hoveredCorner =
            isAnythingHovered ? FindCorner(painter, border) : std::optional<std::size_t>();
        const std::optional<std::size_t> hoveredSide =
            isAnythingHovered && !hoveredCorner.has_value() && !FindTank(painter, level).has_value()
                ? FindSide(painter, border)
                : std::nullopt;

        const auto findColor = [&](bool isChosen, bool isHovered, ImU32 color)
        {
            if (mistake.has_value())
                return MistakeColor;
            if (isChosen)
                return ChosenColor;

            return isHovered ? IM_COL32_WHITE : color;
        };
        for (std::size_t side = 0; side < border.size(); ++side)
            painter.DrawLine(
                PutOnGround(border[side].place), PutOnGround(border[(side + 1) % border.size()].place),
                findColor(m_chosenSide == side, hoveredSide == side, border[side].hasTape ? TapeColor : OpenColor), LineWidth);
        for (std::size_t corner = 0; corner < border.size(); ++corner)
            painter.DrawDot(PutOnGround(border[corner].place), CornerSize,
                            findColor(m_chosenCorner == corner, hoveredCorner == corner, TapeColor));

        if (mistake.has_value())
        {
            const ImVec2 mouse = ImGui::GetIO().MousePos;
            const float distance = ImGui::GetFontSize();
            LevelPainter::DrawText(ImVec2(mouse.x + distance, mouse.y + distance), mistake->c_str());
        }
    }

    void LevelTool::DrawTanks(const LevelPainter& painter, const Level& level) const
    {
        for (const LevelItem& item : CollectItems(level))
        {
            const bool isPlayer = item.kind == LevelItem::Kind::Player;
            if (!isPlayer && item.kind != LevelItem::Kind::Enemy)
                continue;

            const bool isMoved = m_newTankPlace.has_value() && m_heldTank == item;
            const glm::vec3 place = PutOnGround(isMoved ? *m_newTankPlace : Gameplay::GetItemPlace(level, item).place);
            painter.DrawDot(place, TankSize, isPlayer ? PlayerColor : EnemyColor);
            if (const std::optional<ImVec2> onScreen = painter.FindPlace(place); onScreen.has_value())
            {
                const float distance = ImGui::GetFontSize() * TankSize;
                LevelPainter::DrawText(ImVec2(onScreen->x + distance * 1.5f, onScreen->y - distance),
                                       std::string(GetItemName(level, item)).c_str());
            }
        }
    }

    void LevelTool::DrawWindow(LevelHistory& history)
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float fontSize = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(
            ImVec2(viewport->WorkPos.x + viewport->WorkSize.x - fontSize, viewport->WorkPos.y + fontSize * 0.5f),
            ImGuiCond_FirstUseEver, ImVec2(1.0f, 0.0f));

        // The window is long. Where it does not fit into the picture, it can be scrolled.
        const float width = fontSize * 22.0f;
        ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, viewport->WorkSize.y - fontSize));
        if (ImGui::Begin("Level", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse))
        {
            // The mouse on the level may change the same numbers at this moment.
            ImGui::BeginDisabled(m_action != Action::None);
            DrawTitle(history);
            DrawBorderNumbers(history);
            DrawLight(history);
            DrawSenseConditions(history);
            DrawProblems(history);
            ImGui::EndDisabled();
        }
        ImGui::End();
    }

    void LevelTool::DrawTitle(LevelHistory& history)
    {
        if (!m_isTitleTyped)
        {
            m_title.fill('\0');
            history.GetLevel().title.copy(m_title.data(), m_title.size() - 1);
        }
        ImGui::InputText("Title", m_title.data(), m_title.size());
        m_isTitleTyped = ImGui::IsItemActive();
        if (!ImGui::IsItemDeactivatedAfterEdit() || m_title.front() == '\0' || history.GetLevel().title == m_title.data())
            return;

        Level level = history.GetLevel();
        level.title = m_title.data();
        history.Add(std::move(level), {}, {});
    }

    void LevelTool::DrawBorderNumbers(LevelHistory& history)
    {
        ImGui::SeparatorText("Border");
        const Border& border = GetBorder(history.GetLevel());
        glm::vec2 lowest = border.front().place;
        glm::vec2 highest = lowest;
        for (const BorderCorner& corner : border)
        {
            lowest = glm::min(lowest, corner.place);
            highest = glm::max(highest, corner.place);
        }
        ImGui::Text("%.0f x %.0f m, %zu corners", highest.x - lowest.x, highest.y - lowest.y, border.size());

        if (m_chosenCorner.has_value() && *m_chosenCorner < border.size())
        {
            glm::vec2 place = border[*m_chosenCorner].place;
            bool isMoved = ImGui::DragFloat("Corner X", &place.x, 0.1f, -Gameplay::MaxLevelReach, Gameplay::MaxLevelReach,
                                            "%.2f m", ImGuiSliderFlags_AlwaysClamp);
            isMoved |= ImGui::DragFloat("Corner Z", &place.y, 0.1f, -Gameplay::MaxLevelReach, Gameplay::MaxLevelReach,
                                        "%.2f m", ImGuiSliderFlags_AlwaysClamp);
            if (isMoved)
                m_newBorder = MoveCorner(border, *m_chosenCorner, place);
            else if (m_newBorder.has_value() && m_action == Action::None && !ImGui::IsAnyItemActive())
                CommitBorder(history, *std::exchange(m_newBorder, std::nullopt)); // The field was let go

            ImGui::BeginDisabled(IsChanging());
            if (ImGui::Button("Remove Corner"))
                RemoveChosenCorner(history);
            ImGui::EndDisabled();
        }
        else if (m_chosenSide.has_value() && *m_chosenSide < border.size())
        {
            bool hasTape = border[*m_chosenSide].hasTape;
            if (ImGui::Checkbox("Tape on this Side", &hasTape))
            {
                Border changed = border;
                changed[*m_chosenSide].hasTape = hasTape;
                CommitBorder(history, std::move(changed));
            }
            ImGui::SetItemTooltip("Without it something else has to show that nobody can drive on");
        }
        else
            ImGui::TextDisabled("Choose a corner or a side");

        if (!m_mistake.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, MistakeColor);
            ImGui::TextWrapped("Not changed: %s", m_mistake.c_str());
            ImGui::PopStyleColor();
        }
    }

    void LevelTool::DrawLight(LevelHistory& history)
    {
        const auto commit = [&history](const Renderer::SceneLight& light)
        {
            Level level = history.GetLevel();
            if (level.light == light)
                return;

            level.light = light;
            history.Add(std::move(level), {}, {});
        };

        ImGui::SeparatorText("Start the Light From");
        for (std::size_t index = 0; index < LightPresets.size(); ++index)
        {
            if (index > 0)
                ImGui::SameLine();
            if (ImGui::Button(LightPresets[index].name))
                commit(LightPresets[index].light);
        }

        Renderer::SceneLight light = m_newLight.value_or(history.GetLevel().light);
        const Renderer::SceneLight before = light;
        UI::DrawLightControls(light);
        if (light != before)
            m_newLight = light;

        // The choice of a color has a window of its own, which closes some time after the mouse has let go.
        if (m_newLight.has_value() && !ImGui::IsAnyItemActive())
            commit(*std::exchange(m_newLight, std::nullopt));
    }

    Gameplay::SenseConditions LevelTool::GetSenseConditions(const Level& level) const
    {
        return m_newConditions.value_or(level.senseConditions);
    }

    void LevelTool::DrawSenseConditions(LevelHistory& history)
    {
        using Gameplay::SenseConditions;

        ImGui::SeparatorText("Senses of the Enemies");
        SenseConditions conditions = GetSenseConditions(history.GetLevel());
        bool isChanged = ImGui::DragInt("Sight", &conditions.sight, 0.5f, SenseConditions::Min, SenseConditions::Max, "%d %%",
                                        ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("At night or in fog everybody sees less far");
        isChanged |= ImGui::DragInt("Hearing", &conditions.hearing, 0.5f, SenseConditions::Min, SenseConditions::Max, "%d %%",
                                    ImGuiSliderFlags_AlwaysClamp);
        ImGui::SetItemTooltip("Rain drowns engines and shots");
        if (isChanged)
            m_newConditions = conditions;

        // A number is finished when its field is let go.
        if (!m_newConditions.has_value() || ImGui::IsAnyItemActive())
            return;

        const SenseConditions finished = *std::exchange(m_newConditions, std::nullopt);
        if (finished == history.GetLevel().senseConditions)
            return;

        Level level = history.GetLevel();
        level.senseConditions = finished;
        history.Add(std::move(level), {}, {});
    }

    void LevelTool::DrawProblems(const LevelHistory& history)
    {
        ImGui::SeparatorText("Check");
        ImGui::BeginDisabled(IsChanging());
        if (ImGui::Button("Check Level"))
        {
            m_problems = Gameplay::CheckLevel(history.GetLevel());
            m_shownProblem.reset();
        }
        ImGui::EndDisabled();
        if (!m_problems.has_value())
            return;

        if (m_problems->empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, ChosenColor);
            ImGui::TextWrapped("Everything is good: the starts are free and all tanks can be reached");
            ImGui::PopStyleColor();
            return;
        }

        for (std::size_t index = 0; index < m_problems->size(); ++index)
        {
            const std::string& message = (*m_problems)[index].message;
            const ImU32 color = m_shownProblem == index ? IM_COL32_WHITE : MistakeColor;
            const float width = ImGui::GetContentRegionAvail().x;
            const ImVec2 start = ImGui::GetCursorScreenPos();
            const ImVec2 size = ImGui::CalcTextSize(message.c_str(), nullptr, false, width);

            // A line that can be clicked cannot break its text by itself.
            ImGui::PushID(static_cast<int>(index));
            if (ImGui::Selectable("##Problem", m_shownProblem == index, ImGuiSelectableFlags_None, ImVec2(width, size.y)))
            {
                m_shownProblem = index;
                m_isCameraNeeded = true;
            }
            ImGui::PopID();
            ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), start, color, message.c_str(), nullptr,
                                                width);
        }
    }
}
