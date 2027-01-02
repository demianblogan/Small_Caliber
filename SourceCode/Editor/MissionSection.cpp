#include "Editor/MissionSection.h"

#include "Editor/Inspector.h"
#include "Editor/LevelChanges.h"
#include "Editor/MissionChanges.h"
#include "Gameplay/LevelTexts.h"
#include "Gameplay/Missions.h"
#include "UI/PropertyRows.h"

#include <glm/geometric.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;
    using Gameplay::LevelTexts;
    using Gameplay::Mission;
    using Gameplay::MissionType;

    namespace
    {
        constexpr ImU32 ChosenColor = IM_COL32(93, 255, 159, 255);
        constexpr ImU32 OtherColor = IM_COL32(200, 225, 210, 200);
        constexpr ImU32 UnfinishedColor = IM_COL32(255, 211, 77, 255);

        struct TypeText
        {
            const char* name = nullptr;
            const char* meaning = nullptr;
        };

        // In the order of MissionType.
        constexpr std::array<TypeText, Gameplay::MissionTypeNames.size()> TypeTexts{
            TypeText{"Destroy targets", "Done when all targets are destroyed."},
            TypeText{"Reach a place",
                     "Done when the player drives there. A main mission of this type counts only after all main "
                     "missions above it."}};

        // What the list and the fields show of it.
        std::string DescribeText(const Mission& mission, const LevelTexts& texts)
        {
            if (const auto text = texts.find(mission.text); text != texts.end())
                return text->second;
            if (!mission.text.empty())
                return mission.text + " (not in Texts.json)";

            return mission.type.has_value() ? "(no text)" : "(empty mission)";
        }

        bool DrawTypeRow(Mission& mission, glm::vec2 newPlace)
        {
            bool isChanged = false;
            UI::DrawRowName("Type");
            const char* shown =
                mission.type.has_value() ? TypeTexts[static_cast<std::size_t>(*mission.type)].name : "Not chosen";
            if (ImGui::BeginCombo("##Type", shown))
            {
                for (std::size_t index = 0; index < TypeTexts.size(); ++index)
                {
                    const auto type = static_cast<MissionType>(index);
                    const bool isChosen = mission.type == type;
                    const bool isPressed = ImGui::Selectable(TypeTexts[index].name, isChosen);
                    ImGui::SetItemTooltip("%s", TypeTexts[index].meaning);
                    if (!isPressed || isChosen)
                        continue;

                    SetMissionType(mission, type, newPlace);
                    isChanged = true;
                }
                ImGui::EndCombo();
            }

            return isChanged;
        }

        bool DrawTextRow(Mission& mission, const LevelTexts& texts)
        {
            bool isChanged = false;
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted("Text");
            ImGui::SetItemTooltip("What the player reads on the note. The texts are in the file Texts.json of the level");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(-1.0f); // Longer than the other fields: it is a whole sentence
            if (ImGui::BeginCombo("##Text", mission.text.empty() ? "Not chosen" : DescribeText(mission, texts).c_str()))
            {
                if (texts.empty())
                    ImGui::TextDisabled("There are no texts in Texts.json yet");
                for (const auto& [name, text] : texts)
                {
                    ImGui::PushID(name.c_str()); // Two texts may say the same
                    const bool isChosen = mission.text == name;
                    if (ImGui::Selectable(text.c_str(), isChosen) && !isChosen)
                    {
                        mission.text = name;
                        isChanged = true;
                    }
                    ImGui::SetItemTooltip("%s", name.c_str());
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }

            return isChanged;
        }

        bool DrawTargetsRow(Mission& mission)
        {
            bool isChanged = false;
            UI::DrawRowName("Targets");
            const auto drawChoice = [&](const char* name, const char* meaning, bool isChosen)
            {
                const bool isPressed = ImGui::Selectable(name, isChosen);
                ImGui::SetItemTooltip("%s", meaning);

                return isPressed && !isChosen;
            };
            if (ImGui::BeginCombo("##Targets", mission.targets.has_value() ? "Chosen ones" : "All enemies"))
            {
                if (drawChoice("All enemies", "Also those that are added to the level later.", !mission.targets.has_value()))
                {
                    mission.targets.reset();
                    isChanged = true;
                }
                if (drawChoice("Chosen ones", "Click the tanks on the level.", mission.targets.has_value()))
                {
                    mission.targets.emplace();
                    isChanged = true;
                }
                ImGui::EndCombo();
            }
            if (mission.targets.has_value())
            {
                ImGui::Text("%zu chosen", mission.targets->size());
                DrawKeys("Click on a tank: add it or take it out");
            }

            return isChanged;
        }
    }

    void MissionSection::Reset() noexcept
    {
        m_action = Action::None;
        m_newMission.reset();
        m_newStarSeconds.reset();
        m_shownPlace.reset();
    }

    void MissionSection::ForgetChoice() noexcept
    {
        Reset();
        m_chosenMission.reset();
    }

    bool MissionSection::IsAnyChosen() const noexcept
    {
        return m_chosenMission.has_value();
    }

    bool MissionSection::IsChanging() const noexcept
    {
        return m_action != Action::None || m_newMission.has_value() || m_newStarSeconds.has_value();
    }

    bool MissionSection::Update(const LevelPainter& painter, glm::vec2 mouseOnGround, bool isMouseOverLevel, bool isFree,
                                LevelHistory& history)
    {
        m_mouseOnGround = mouseOnGround;
        m_isMouseOverLevel = isMouseOverLevel;
        if (m_action != Action::None)
        {
            if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
                Pull(history.GetLevel(), isFree);
            else
            {
                m_action = Action::None;
                CommitMission(history);
            }

            return true;
        }
        if (IsChanging()) // In the inspector
            return false;

        ForgetMissingMission(history.GetLevel());
        const std::optional<Hovered> hovered = FindHovered(painter, history.GetLevel());
        if (!hovered.has_value())
            return false;
        if (!ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            return true;

        switch (hovered->kind)
        {
            case Hovered::Kind::Place:
                m_chosenMission = hovered->index;
                m_action = Action::MovingPlace;
                m_grip = history.GetLevel().missions[hovered->index].place - mouseOnGround;
                break;
            case Hovered::Kind::Circle:
                m_action = Action::ChangingRadius;
                break;
            case Hovered::Kind::Target:
            {
                Level level = history.GetLevel();
                ToggleTarget(level, *m_chosenMission, hovered->index);
                history.Add(std::move(level), {}, {});
                break;
            }
        }

        return true;
    }

    bool MissionSection::IsPulling() const noexcept
    {
        return m_action != Action::None;
    }

    std::optional<glm::vec2> MissionSection::TakeShownPlace() noexcept
    {
        return std::exchange(m_shownPlace, std::nullopt);
    }

    std::optional<MissionSection::Hovered> MissionSection::FindHovered(const LevelPainter& painter, const Level& level) const
    {
        constexpr float TankReach = 2.2f; // In meters, from the middle of a tank

        if (!m_isMouseOverLevel)
            return std::nullopt;

        const Mission* const chosen = m_chosenMission.has_value() ? &level.missions[*m_chosenMission] : nullptr;
        if (chosen != nullptr && chosen->type == MissionType::ReachPlace)
        {
            // First of all, because several missions may have the same place.
            if (painter.IsMouseAt(PutOnGround(chosen->place)))
                return Hovered{Hovered::Kind::Place, *m_chosenMission};

            const glm::vec2 way = m_mouseOnGround - chosen->place;
            if (const float distance = glm::length(way);
                distance > 0.0f && painter.IsMouseAt(PutOnGround(chosen->place + way / distance * chosen->radius)))
                return Hovered{Hovered::Kind::Circle, *m_chosenMission};
        }
        else if (chosen != nullptr && chosen->targets.has_value())
        {
            std::optional<Hovered> nearest;
            float nearestDistance = TankReach;
            for (std::size_t index = 0; index < level.enemies.size(); ++index)
                if (const float distance = glm::distance(level.enemies[index].place, m_mouseOnGround);
                    distance < nearestDistance || painter.IsMouseAt(PutOnGround(level.enemies[index].place)))
                {
                    nearest = Hovered{Hovered::Kind::Target, index};
                    nearestDistance = distance;
                }
            if (nearest.has_value())
                return nearest;
        }

        for (std::size_t index = 0; index < level.missions.size(); ++index)
            if (level.missions[index].type == MissionType::ReachPlace &&
                painter.IsMouseAt(PutOnGround(level.missions[index].place)))
                return Hovered{Hovered::Kind::Place, index};

        return std::nullopt;
    }

    void MissionSection::Pull(const Level& level, bool isFree)
    {
        constexpr float CrateReach = 2.0f; // In meters

        // A click alone moves nothing.
        if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            return;

        Mission mission = GetMission(level, *m_chosenMission);
        if (m_action == Action::MovingPlace)
        {
            const glm::vec2 place = RoundPlace(m_mouseOnGround + m_grip);
            mission.place = isFree ? place : FindSupplyCrate(level, place, CrateReach).value_or(place);
        }
        else
        {
            constexpr float StepsPerMeter = 10.0f;

            const float radius = glm::distance(m_mouseOnGround, mission.place);
            mission.radius = std::clamp(std::round(radius * StepsPerMeter) / StepsPerMeter, Gameplay::MinMissionRadius,
                                        Gameplay::MaxMissionRadius);
        }
        m_newMission = std::move(mission);
    }

    const Mission& MissionSection::GetMission(const Level& level, std::size_t index) const
    {
        return m_newMission.has_value() && m_chosenMission == index ? *m_newMission : level.missions[index];
    }

    void MissionSection::CommitMission(LevelHistory& history)
    {
        if (!m_newMission.has_value())
            return;

        const Mission mission = *std::exchange(m_newMission, std::nullopt);
        const Mission& old = history.GetLevel().missions[*m_chosenMission];
        if (mission.place == old.place && mission.radius == old.radius)
            return;

        Level level = history.GetLevel();
        level.missions[*m_chosenMission] = mission;
        history.Add(std::move(level), {}, {});
    }

    void MissionSection::DrawOnLevel(const LevelPainter& painter, const Level& level) const
    {
        constexpr float TargetRadius = 3.0f; // In meters, around a tank

        // In heights of the text.
        constexpr float MiddleSize = 0.4f;
        constexpr float ChosenWidth = 0.2f;
        constexpr float OtherWidth = 0.1f;

        const auto isShown = [&](std::size_t index) { return m_chosenMission == index && index < level.missions.size(); };
        const std::optional<Hovered> hovered = IsPulling() || (m_chosenMission.has_value() && !isShown(*m_chosenMission))
                                                   ? std::nullopt
                                                   : FindHovered(painter, level);
        const auto isHovered = [&](Hovered::Kind kind, std::size_t index)
        { return hovered.has_value() && hovered->kind == kind && hovered->index == index; };

        for (std::size_t index = 0; index < level.missions.size(); ++index)
        {
            const Mission& mission = GetMission(level, index);
            const bool isChosen = isShown(index);
            if (mission.type == MissionType::ReachPlace)
            {
                const ImU32 color = isChosen ? ChosenColor : OtherColor;
                painter.DrawOutline(CreateEllipse(mission.place, glm::vec2(mission.radius), 0.0f),
                                    isHovered(Hovered::Kind::Circle, index) ? IM_COL32_WHITE : color,
                                    isChosen ? ChosenWidth : OtherWidth);
                const glm::vec3 middle = PutOnGround(mission.place);
                painter.DrawDot(middle, MiddleSize, isHovered(Hovered::Kind::Place, index) ? IM_COL32_WHITE : color);
                if (const std::optional<ImVec2> onScreen = painter.FindPlace(middle); onScreen.has_value())
                    LevelPainter::DrawText(
                        ImVec2(onScreen->x + ImGui::GetFontSize(), onScreen->y + ImGui::GetFontSize() * 0.5f),
                        DescribeText(mission, level.texts).c_str());
            }
            else if (isChosen)
                for (std::size_t enemy = 0; enemy < level.enemies.size(); ++enemy)
                {
                    const bool isMarked = isHovered(Hovered::Kind::Target, enemy);
                    if (IsTarget(mission, level.enemies[enemy]))
                        painter.DrawOutline(CreateEllipse(level.enemies[enemy].place, glm::vec2(TargetRadius), 0.0f),
                                            isMarked ? IM_COL32_WHITE : ChosenColor, ChosenWidth);
                    else if (isMarked)
                        painter.DrawOutline(CreateEllipse(level.enemies[enemy].place, glm::vec2(TargetRadius), 0.0f),
                                            IM_COL32_WHITE, OtherWidth);
                }
        }
    }

    void MissionSection::ForgetMissingMission(const Level& level) noexcept
    {
        if (m_chosenMission.has_value() && *m_chosenMission >= level.missions.size())
            m_chosenMission.reset();
    }

    void MissionSection::Draw(LevelHistory& history, glm::vec2 middleOfPicture)
    {
        ForgetMissingMission(history.GetLevel());

        ImGui::PushID("Missions"); // Other lists of the panel have the same numbers
        DrawSubheading("Main missions");
        DrawList(history.GetLevel(), false);
        DrawSubheading("Additional missions");
        DrawList(history.GetLevel(), true);
        if (!std::ranges::contains(Gameplay::CollectFinishedMissions(history.GetLevel()), false, &Mission::isAdditional))
            ImGui::TextWrapped("Without a finished main mission nobody can win this level.");

        DrawButtons(history);
        if (m_chosenMission.has_value())
            DrawMission(history, middleOfPicture);
        DrawStarTime(history);
        ImGui::PopID();
    }

    void MissionSection::DrawList(const Level& level, bool isAdditional)
    {
        bool isAnythingThere = false;
        ImGui::Indent();
        for (std::size_t index = 0; index < level.missions.size(); ++index)
        {
            const Mission& mission = level.missions[index];
            if (mission.isAdditional != isAdditional)
                continue;

            isAnythingThere = true;
            const bool isChosen = m_chosenMission == index;
            const ImU32 usualColor = ImGui::GetColorU32(mission.isHidden && !isChosen ? ImGuiCol_TextDisabled : ImGuiCol_Text);
            const ImU32 color = Gameplay::IsFinished(mission, level.texts) ? usualColor : UnfinishedColor;
            if (DrawTextChoice(static_cast<int>(index), DescribeText(mission, level.texts).c_str(), isChosen, color))
                Choose(level, index);
        }
        if (!isAnythingThere)
            ImGui::TextDisabled("None");
        ImGui::Unindent();
    }

    void MissionSection::Choose(const Level& level, std::size_t mission)
    {
        m_chosenMission = mission;
        if (level.missions[mission].type == MissionType::ReachPlace)
            m_shownPlace = level.missions[mission].place;
    }

    void MissionSection::DrawButtons(LevelHistory& history)
    {
        const std::vector<Mission>& missions = history.GetLevel().missions;
        const float distance = ImGui::GetStyle().ItemSpacing.x;
        const ImVec2 size((ImGui::GetContentRegionAvail().x - distance) * 0.5f, 0.0f);
        const auto commit = [&history](std::vector<Mission> changed)
        {
            Level level = history.GetLevel();
            level.missions = std::move(changed);
            TidyTargets(level);
            history.Add(std::move(level), {}, {});
        };

        ImGui::Spacing();
        ImGui::BeginDisabled(IsChanging());
        if (ImGui::Button("Add mission", size))
        {
            std::vector<Mission> changed = missions;
            m_chosenMission = changed.size();
            changed.emplace_back(); // The designer decides everything about it
            commit(std::move(changed));
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!m_chosenMission.has_value());
        const bool isDeleted = ImGui::Button("Delete", size);
        ImGui::EndDisabled();
        if (isDeleted)
        {
            std::vector<Mission> changed = history.GetLevel().missions;
            changed.erase(changed.begin() + static_cast<std::ptrdiff_t>(*m_chosenMission));
            m_chosenMission.reset();
            commit(std::move(changed));
        }

        const auto drawMoveButton = [&](const char* label, MissionDirection direction)
        {
            const std::vector<Mission>& current = history.GetLevel().missions;
            const std::optional<std::size_t> next =
                m_chosenMission.has_value() ? FindNextMission(current, *m_chosenMission, direction) : std::nullopt;
            ImGui::BeginDisabled(!next.has_value());
            const bool isPressed = ImGui::Button(label, size);
            ImGui::EndDisabled();
            if (!isPressed)
                return;

            std::vector<Mission> changed = current;
            std::swap(changed[*m_chosenMission], changed[*next]);
            m_chosenMission = next;
            commit(std::move(changed));
        };
        drawMoveButton("Move up", MissionDirection::Up);
        ImGui::SameLine();
        drawMoveButton("Move down", MissionDirection::Down);
        ImGui::EndDisabled();
    }

    void MissionSection::DrawMission(LevelHistory& history, glm::vec2 middleOfPicture)
    {
        Mission mission = GetMission(history.GetLevel(), *m_chosenMission);

        ImGui::PushID(static_cast<int>(*m_chosenMission));
        DrawSubheading("Mission settings");
        ImGui::BeginDisabled(IsChanging());
        bool isChanged = DrawTypeRow(mission, middleOfPicture);
        isChanged |= DrawTextRow(mission, history.GetLevel().texts);
        if (mission.type == MissionType::DestroyTargets)
            isChanged |= DrawTargetsRow(mission);
        isChanged |= UI::DrawCheckboxRow("Additional", mission.isAdditional,
                                         "The level can be won without it. All additional missions together give a star");
        isChanged |= UI::DrawCheckboxRow("Hidden at first", mission.isHidden,
                                         "The player learns of it when the missions above it are done");
        ImGui::EndDisabled();
        if (mission.type == MissionType::ReachPlace && !isChanged)
            DrawPlace(history.GetLevel());
        ImGui::PopID();

        // A number is finished when its field is let go.
        if (m_newMission.has_value() && !IsPulling() && !ImGui::IsAnyItemActive())
            CommitMission(history);
        if (!isChanged)
            return;

        Level level = history.GetLevel();
        level.missions[*m_chosenMission] = std::move(mission);
        TidyTargets(level);
        history.Add(std::move(level), {}, {});
    }

    void MissionSection::DrawPlace(const Level& level)
    {
        constexpr UI::NumberLimits PlaceLimits{
            .min = -Gameplay::MaxLevelReach, .max = Gameplay::MaxLevelReach, .step = 0.5f, .format = "%.2f m"};
        constexpr UI::NumberLimits RadiusLimits{
            .min = Gameplay::MinMissionRadius, .max = Gameplay::MaxMissionRadius, .step = 0.5f, .format = "%.1f m"};

        Mission mission = GetMission(level, *m_chosenMission);
        bool isChanged = UI::DrawNumberRow("Position X", mission.place.x, PlaceLimits);
        isChanged |= UI::DrawNumberRow("Position Z", mission.place.y, PlaceLimits);
        isChanged |= UI::DrawNumberRow("Radius", mission.radius, RadiusLimits);
        if (FindSupplyCrate(level, mission.place, 0.0f).has_value())
            ImGui::TextWrapped("It belongs to the supply crate and moves with it.");
        DrawKeys("Drag the middle: move it, also onto a supply crate\nDrag the circle: change the radius");
        if (!isChanged)
            return;

        mission.place = RoundPlace(mission.place);
        m_newMission = std::move(mission);
    }

    void MissionSection::DrawStarTime(LevelHistory& history)
    {
        constexpr int UsualSeconds = 120;
        constexpr UI::NumberLimits Limits{
            .min = Gameplay::MinStarSeconds, .max = Gameplay::MaxStarSeconds, .step = 5.0f, .format = "%d s"};

        const auto commit = [&history](std::optional<int> seconds)
        {
            if (seconds == history.GetLevel().starSeconds)
                return;

            Level level = history.GetLevel();
            level.starSeconds = seconds;
            history.Add(std::move(level), {}, {});
        };

        ImGui::Separator();
        bool hasStar = history.GetLevel().starSeconds.has_value();
        if (UI::DrawCheckboxRow("Star for speed", hasStar, "Who wins the level in this time gets a star"))
        {
            m_newStarSeconds.reset();
            commit(hasStar ? std::optional(UsualSeconds) : std::nullopt);
        }
        if (!history.GetLevel().starSeconds.has_value())
            return;

        int seconds = m_newStarSeconds.value_or(*history.GetLevel().starSeconds);
        if (UI::DrawNumberRow("Time", seconds, Limits))
            m_newStarSeconds = seconds;

        // A number is finished when its field is let go.
        if (m_newStarSeconds.has_value() && !ImGui::IsAnyItemActive())
            commit(std::exchange(m_newStarSeconds, std::nullopt));
    }
}
