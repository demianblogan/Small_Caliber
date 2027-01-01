#include "UI/MissionsMenu.h"

#include <imgui.h>

#include <algorithm>

namespace SmallCaliber::UI
{
    using Gameplay::MissionResult;
    using Gameplay::MissionState;

    namespace
    {
        std::vector<MissionState> CreateExample()
        {
            return {
                {.title = "Destroy all Scouts", .total = 3},
                {.title = "Find the prisoner"},
                {.title = "Bring the prisoner to the exit before the bridge is blown up",
                 .isHidden = true,
                 .secondsLeft = 240.0f},
                {.title = "Destroy the fuel tanks", .isAdditional = true, .total = 4},
                {.title = "Stay unnoticed", .isAdditional = true},
            };
        }
    }

    void MissionsMenu::Draw()
    {
        if (!ImGui::BeginMenu("Missions"))
            return;

        // The menu stays open, so the note can be watched after every click.
        ImGui::PushItemFlag(ImGuiItemFlags_AutoClosePopups, false);
        bool isShown = !m_example.empty();
        if (ImGui::MenuItem("Show Example", nullptr, &isShown))
            m_example = isShown ? CreateExample() : std::vector<MissionState>();
        ImGui::Separator();
        ImGui::BeginDisabled(m_example.empty());
        if (ImGui::MenuItem("Advance Main Mission"))
            Advance(false);
        if (ImGui::MenuItem("Advance Additional Mission"))
            Advance(true);
        if (ImGui::MenuItem("Fail Additional Mission"))
            Fail();
        ImGui::EndDisabled();
        ImGui::PopItemFlag();

        ImGui::EndMenu();
    }

    void MissionsMenu::Update(float seconds)
    {
        for (MissionState& mission : m_example)
            if (mission.secondsLeft.has_value() && !mission.isHidden && mission.result == MissionResult::Open)
                mission.secondsLeft = std::max(*mission.secondsLeft - seconds, 0.0f);
    }

    std::span<const MissionState> MissionsMenu::GetExample() const noexcept
    {
        return m_example;
    }

    void MissionsMenu::Advance(bool isAdditional)
    {
        const auto isOpen = [&](const MissionState& mission)
        { return mission.isAdditional == isAdditional && mission.result == MissionResult::Open; };
        const auto mission = std::ranges::find_if(m_example, isOpen);
        if (mission == m_example.end())
            return;

        if (mission->count < mission->total)
            ++mission->count;
        if (mission->count < mission->total)
            return;

        mission->result = MissionResult::Done;
        if (const auto next = std::ranges::find_if(m_example, isOpen); next != m_example.end())
            next->isHidden = false;
    }

    void MissionsMenu::Fail()
    {
        const auto mission = std::ranges::find_if(m_example, [](const MissionState& state)
                                                  { return state.isAdditional && state.result == MissionResult::Open; });
        if (mission != m_example.end())
            mission->result = MissionResult::Failed;
    }
}
