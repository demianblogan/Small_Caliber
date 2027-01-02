#include "Editor/MissionSection.h"

#include "Editor/Inspector.h"
#include "Editor/MissionChanges.h"
#include "Gameplay/LevelTexts.h"
#include "Gameplay/Missions.h"
#include "UI/PropertyRows.h"

#include <imgui.h>

#include <algorithm>
#include <array>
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

        // So far there is nothing else to choose.
        void DrawTargetsRow()
        {
            UI::DrawRowName("Targets");
            if (ImGui::BeginCombo("##Targets", "All enemies"))
            {
                static_cast<void>(ImGui::Selectable("All enemies", true));
                ImGui::EndCombo();
            }
        }
    }

    void MissionSection::Reset() noexcept
    {
        m_newStarSeconds.reset();
    }

    void MissionSection::ForgetChoice() noexcept
    {
        m_chosenMission.reset();
    }

    bool MissionSection::IsChanging() const noexcept
    {
        return m_newStarSeconds.has_value();
    }

    void MissionSection::Draw(LevelHistory& history, glm::vec2 middleOfPicture)
    {
        // After an undo the chosen one may be gone.
        if (m_chosenMission.has_value() && *m_chosenMission >= history.GetLevel().missions.size())
            m_chosenMission.reset();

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
                m_chosenMission = index;
        }
        if (!isAnythingThere)
            ImGui::TextDisabled("None");
        ImGui::Unindent();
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
        Mission mission = history.GetLevel().missions[*m_chosenMission];

        ImGui::PushID(static_cast<int>(*m_chosenMission));
        DrawSubheading("Mission settings");
        bool isChanged = DrawTypeRow(mission, middleOfPicture);
        isChanged |= DrawTextRow(mission, history.GetLevel().texts);
        if (mission.type == MissionType::DestroyTargets)
            DrawTargetsRow();
        isChanged |= UI::DrawCheckboxRow("Additional", mission.isAdditional,
                                         "The level can be won without it. All additional missions together give a star");
        isChanged |= UI::DrawCheckboxRow("Hidden at first", mission.isHidden,
                                         "The player learns of it when the missions above it are done");
        ImGui::PopID();
        if (!isChanged)
            return;

        Level level = history.GetLevel();
        level.missions[*m_chosenMission] = std::move(mission);
        history.Add(std::move(level), {}, {});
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
