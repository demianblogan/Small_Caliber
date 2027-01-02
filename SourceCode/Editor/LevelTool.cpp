#include "Editor/LevelTool.h"

#include "Editor/Inspector.h"
#include "Editor/LevelChanges.h"
#include "Gameplay/LevelBorder.h"
#include "Gameplay/LevelBuilding.h"
#include "Gameplay/LevelItems.h"
#include "Input/Key.h"
#include "UI/LightControls.h"
#include "UI/PropertyRows.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::BorderCorner;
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
    }

    void LevelTool::Reset() noexcept
    {
        m_action = Action::None;
        m_chosenCorner.reset();
        m_chosenSide.reset();
        m_newBorder.reset();
        m_newLandMargin.reset();
        m_newLight.reset();
        m_newConditions.reset();
        m_isTitleTyped = false;
        m_missionSection.Reset();
        m_mistake.clear();
    }

    void LevelTool::StartLevel() noexcept
    {
        ForgetProblems();
        m_missionSection.ForgetChoice();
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
        const bool isAnythingChosen = m_chosenCorner.has_value() || m_chosenSide.has_value() || IsChanging();
        if (isCancelPressed && !isColorChosen && isAnythingChosen) // The window of the color is closed by a click beside it
        {
            Reset();

            return true;
        }
        if (isCancelPressed && !isColorChosen && m_missionSection.IsAnyChosen())
        {
            m_missionSection.ForgetChoice();

            return true;
        }

        m_isMouseOverLevel = !ImGui::GetIO().WantCaptureMouse && ImGui::IsMousePosValid();
        if (ImGui::IsMousePosValid())
            m_mouseOnGround = FindMouseOnGround(camera, aspectRatio);

        // The missions first: their places lie inside of the border.
        const LevelPainter painter(camera, aspectRatio);
        if (m_missionSection.IsPulling() || !IsChanging())
            if (m_missionSection.Update(painter, m_mouseOnGround, m_isMouseOverLevel, isFree, history))
                return true;

        if (m_action != Action::None)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                Move(history.GetLevel(), isFree);
            else
                Finish(history);

            return true;
        }

        if (IsChanging()) // In the inspector
            return true;
        if (isDeletePressed && m_chosenCorner.has_value())
        {
            RemoveChosenCorner(history);
            return true;
        }

        const Border& border = history.GetLevel().border;
        const bool isClicked = m_isMouseOverLevel && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        if (isClicked)
            PressButton(painter, history.GetLevel());

        return m_isMouseOverLevel && (FindCorner(painter, border).has_value() || FindSide(painter, border).has_value());
    }

    bool LevelTool::IsChanging() const noexcept
    {
        return m_action != Action::None || m_newBorder.has_value() || m_newLight.has_value() || m_newConditions.has_value() ||
               m_newLandMargin.has_value() || m_isTitleTyped || m_missionSection.IsChanging();
    }

    const std::optional<Renderer::SceneLight>& LevelTool::GetNewLight() const noexcept
    {
        return m_newLight;
    }

    std::optional<glm::vec2> LevelTool::TakeShownPlace() noexcept
    {
        if (const std::optional<glm::vec2> place = m_missionSection.TakeShownPlace(); place.has_value())
            return place;
        if (!std::exchange(m_isCameraNeeded, false) || !m_problems.has_value() || !m_shownProblem.has_value())
            return std::nullopt;

        return (*m_problems)[*m_shownProblem].place;
    }

    void LevelTool::Draw(const Renderer::Camera& camera, float aspectRatio, LevelHistory& history)
    {
        const LevelPainter painter(camera, aspectRatio);
        DrawBorder(painter, history.GetLevel());
        DrawTanks(painter, history.GetLevel());
        m_missionSection.DrawOnLevel(painter, history.GetLevel());
        if (m_problems.has_value() && m_shownProblem.has_value() && (*m_problems)[*m_shownProblem].place.has_value())
        {
            constexpr float Radius = 3.0f; // In meters

            const glm::vec2 place = *(*m_problems)[*m_shownProblem].place;
            painter.DrawOutline(CreateEllipse(place, glm::vec2(Radius), 0.0f), MistakeColor, LineWidth);
        }

        const glm::vec3 middle = Renderer::FindPointAtHeight(camera, aspectRatio, glm::vec2(0.0f), 0.0f);
        DrawInspector(history, glm::vec2(middle.x, middle.z));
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
        }
    }

    void LevelTool::Finish(LevelHistory& history)
    {
        m_action = Action::None;
        if (m_newBorder.has_value())
            CommitBorder(history, *std::exchange(m_newBorder, std::nullopt));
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

    void LevelTool::DrawBorder(const LevelPainter& painter, const Level& level) const
    {
        const Border& border = GetBorder(level);
        const std::optional<std::string> mistake =
            m_newBorder.has_value() ? Gameplay::FindBorderMistake(border) : std::nullopt;

        const bool isAnythingHovered = m_isMouseOverLevel && m_action == Action::None;
        const std::optional<std::size_t> hoveredCorner =
            isAnythingHovered ? FindCorner(painter, border) : std::optional<std::size_t>();
        const std::optional<std::size_t> hoveredSide =
            isAnythingHovered && !hoveredCorner.has_value() ? FindSide(painter, border) : std::nullopt;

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

    void LevelTool::DrawTanks(const LevelPainter& painter, const Level& level)
    {
        for (const LevelItem& item : CollectItems(level))
        {
            const bool isPlayer = item.kind == LevelItem::Kind::Player;
            if (!isPlayer && item.kind != LevelItem::Kind::Enemy)
                continue;

            const glm::vec3 place = PutOnGround(Gameplay::GetItemPlace(level, item).place);
            painter.DrawDot(place, TankSize, isPlayer ? PlayerColor : EnemyColor);
            if (const std::optional<ImVec2> onScreen = painter.FindPlace(place); onScreen.has_value())
            {
                const float distance = ImGui::GetFontSize() * TankSize;
                LevelPainter::DrawText(ImVec2(onScreen->x + distance * 1.5f, onScreen->y - distance),
                                       std::string(GetItemName(level, item)).c_str());
            }
        }
    }

    int LevelTool::GetLandMargin(const Level& level) const noexcept
    {
        return m_newLandMargin.value_or(level.landMargin);
    }

    void LevelTool::DrawInspector(LevelHistory& history, glm::vec2 middleOfPicture)
    {
        if (BeginInspector("Level settings", {}))
        {
            // The mouse on the level may change the same numbers at this moment.
            ImGui::BeginDisabled(m_action != Action::None || m_missionSection.IsPulling());
            DrawTitle(history);
            if (BeginSection("Missions"))
                m_missionSection.Draw(history, middleOfPicture);
            if (BeginSection("Border for tanks"))
                DrawBorderNumbers(history);
            if (BeginSection("Land"))
                DrawLand(history);
            if (BeginSection("Light"))
                DrawLight(history);
            if (BeginSection("Senses of all enemies"))
                DrawSenseConditions(history);
            if (BeginSection("Search for mistakes"))
                DrawProblems(history);
            ImGui::EndDisabled();
        }
        EndInspector();
    }

    void LevelTool::DrawTitle(LevelHistory& history)
    {
        if (!m_isTitleTyped)
        {
            m_title.fill('\0');
            history.GetLevel().title.copy(m_title.data(), m_title.size() - 1);
        }
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Title");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1.0f);
        ImGui::InputText("##Title", m_title.data(), m_title.size());
        m_isTitleTyped = ImGui::IsItemActive();
        if (!ImGui::IsItemDeactivatedAfterEdit() || m_title.front() == '\0' || history.GetLevel().title == m_title.data())
            return;

        Level level = history.GetLevel();
        level.title = m_title.data();
        history.Add(std::move(level), {}, {});
    }

    void LevelTool::DrawLand(LevelHistory& history)
    {
        const World::LevelSize size = Gameplay::CalculateLevelSize(history.GetLevel());
        int margin = GetLandMargin(history.GetLevel());
        if (UI::DrawNumberRow(
                "Outside of the border", margin,
                UI::NumberLimits{.min = Gameplay::MinLandMargin, .max = Gameplay::MaxLandMargin, .format = "%d m"},
                "So far the ground can be painted and covered with things beyond the border"))
            m_newLandMargin = margin;
        ImGui::Text("The whole land: %.0f x %.0f m", size.width + static_cast<float>(margin * 2),
                    size.depth + static_cast<float>(margin * 2));

        // A number is finished when its field is let go.
        if (!m_newLandMargin.has_value() || ImGui::IsAnyItemActive())
            return;

        Level level = history.GetLevel();
        level.landMargin = *std::exchange(m_newLandMargin, std::nullopt);
        if (level.landMargin != history.GetLevel().landMargin)
            history.Add(std::move(level), {}, {});
    }

    void LevelTool::DrawBorderNumbers(LevelHistory& history)
    {
        ImGui::TextWrapped("No tank can leave it. Yellow sides have a tape, blue ones have none.");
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
            constexpr UI::NumberLimits PlaceLimits{
                .min = -Gameplay::MaxLevelReach, .max = Gameplay::MaxLevelReach, .step = 0.5f, .format = "%.2f m"};

            glm::vec2 place = border[*m_chosenCorner].place;
            bool isMoved = UI::DrawNumberRow("Corner position X", place.x, PlaceLimits);
            isMoved |= UI::DrawNumberRow("Corner position Z", place.y, PlaceLimits);
            if (isMoved)
                m_newBorder = MoveCorner(border, *m_chosenCorner, place);
            else if (m_newBorder.has_value() && m_action == Action::None && !ImGui::IsAnyItemActive())
                CommitBorder(history, *std::exchange(m_newBorder, std::nullopt)); // The field was let go

            ImGui::BeginDisabled(IsChanging());
            if (ImGui::Button("Remove the corner"))
                RemoveChosenCorner(history);
            ImGui::EndDisabled();
        }
        else if (m_chosenSide.has_value() && *m_chosenSide < border.size())
        {
            bool hasTape = border[*m_chosenSide].hasTape;
            if (UI::DrawCheckboxRow("Tape on this side", hasTape,
                                    "Without it something else has to show that nobody can drive on"))
            {
                Border changed = border;
                changed[*m_chosenSide].hasTape = hasTape;
                CommitBorder(history, std::move(changed));
            }
        }
        else
            DrawKeys("Drag a corner or a side: move it\nDouble click on a side: new corner");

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

        SenseConditions conditions = GetSenseConditions(history.GetLevel());
        constexpr UI::NumberLimits Limits{
            .min = SenseConditions::Min, .max = SenseConditions::Max, .step = 5.0f, .format = "%d %%"};

        bool isChanged = UI::DrawNumberRow("Sight", conditions.sight, Limits, "At night or in fog everybody sees less far");
        isChanged |= UI::DrawNumberRow("Hearing", conditions.hearing, Limits, "Rain drowns engines and shots");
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
        ImGui::TextWrapped("Finds tanks that start in an obstacle, in the water or outside of the border, points of a route "
                           "that cannot be reached, open sides of the border, and missions that are not finished.");
        ImGui::BeginDisabled(IsChanging());
        if (ImGui::Button("Search", ImVec2(-1.0f, 0.0f)))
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
            ImGui::TextWrapped("No mistakes: all tanks stand free and can be reached, and all missions are finished");
            ImGui::PopStyleColor();
            return;
        }

        for (std::size_t index = 0; index < m_problems->size(); ++index)
        {
            const std::string& message = (*m_problems)[index].message;
            const ImU32 color = m_shownProblem == index ? IM_COL32_WHITE : MistakeColor;
            if (DrawTextChoice(static_cast<int>(index), message.c_str(), m_shownProblem == index, color))
            {
                m_shownProblem = index;
                m_isCameraNeeded = true;
            }
        }
    }
}
