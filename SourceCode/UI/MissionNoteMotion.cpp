#include "UI/MissionNoteMotion.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>

namespace SmallCaliber::UI
{
    namespace
    {
        // All in seconds.
        constexpr double TimeToRead = 3.0; // At the start of a level
        constexpr double FlightTime = 0.9;
        constexpr double TimeInCorner = 0.7; // Before the note hides
        constexpr double TimeToComeOut = 0.5;

        // Begins and ends slowly.
        float Smooth(double share)
        {
            const auto x = static_cast<float>(std::clamp(share, 0.0, 1.0));

            return x < 0.5f ? 4.0f * x * x * x : 1.0f - std::pow(2.0f - 2.0f * x, 3.0f) * 0.5f;
        }
    }

    bool MissionNoteMotion::Entry::IsOver() const noexcept
    {
        return endAge.has_value() && *endAge >= 0.0f;
    }

    std::string MissionNoteMotion::Entry::FormatNumber() const
    {
        if (secondsLeft.has_value())
        {
            // The last second is over only at 0.
            const int seconds = static_cast<int>(std::ceil(std::max(*secondsLeft, 0.0f)));
            return std::format("{}:{:02}", seconds / 60, seconds % 60);
        }

        return total > 0 ? std::format("{}/{}", count, total) : std::string();
    }

    void MissionNoteMotion::Update(std::span<const Gameplay::MissionState> missions, double time)
    {
        const bool isSame = std::ranges::equal(
            missions, m_missions, [](const Gameplay::MissionState& state, const Mission& mission)
            { return state.title == mission.state.title && state.isAdditional == mission.state.isAdditional; });
        if (!m_time.has_value() || time < *m_time || !isSame)
            Begin(missions, time);

        const auto seconds = static_cast<float>(time - *m_time);
        m_time = time;
        TakeChanges(missions);

        constexpr float SlideTime = 0.42f; // In seconds
        const float step = seconds / SlideTime;
        m_slide = std::clamp(m_slide + (IsWanted() ? step : -step), 0.0f, 1.0f);

        m_entries.clear();
        for (const Mission& mission : m_missions)
        {
            if (!mission.appearTime.has_value())
                continue;

            const auto calculateAge = [&](double start) { return static_cast<float>(time - start); };
            Entry& entry = m_entries.emplace_back();
            entry.title = mission.state.title;
            entry.isAdditional = mission.state.isAdditional;
            entry.isFailed = mission.state.result == Gameplay::MissionResult::Failed;
            entry.count = time < mission.countTime ? mission.previousCount : mission.state.count;
            entry.total = mission.state.total;
            entry.secondsLeft = mission.state.secondsLeft;
            entry.appearAge = calculateAge(*mission.appearTime);
            entry.countAge = calculateAge(mission.countTime);
            if (mission.endTime.has_value())
                entry.endAge = calculateAge(*mission.endTime);
        }
    }

    void MissionNoteMotion::Begin(std::span<const Gameplay::MissionState> missions, double time)
    {
        m_missions.clear();
        for (const Gameplay::MissionState& state : missions)
        {
            Mission& mission = m_missions.emplace_back(Mission{.state = state, .previousCount = state.count});
            if (!state.isHidden)
                mission.appearTime = LongAgo;
            if (state.result != Gameplay::MissionResult::Open)
                mission.endTime = LongAgo;
        }
        m_time = time;
        m_startTime = time;
        m_lookOutEnd = LongAgo;
        m_isOpen = false;
        m_slide = 1.0f;
    }

    void MissionNoteMotion::TakeChanges(std::span<const Gameplay::MissionState> missions)
    {
        constexpr double TimeForChange = 2.4;     // In seconds
        constexpr double TimeForNewMission = 3.6; // Somebody has to read it
        constexpr double WritingDelay = 0.6;      // After the tick at the mission before it

        for (std::size_t index = 0; index < missions.size(); ++index)
        {
            const Gameplay::MissionState& state = missions[index];
            Mission& mission = m_missions[index];
            if (state.count != mission.state.count)
            {
                // A change that nobody has seen yet goes on waiting for the note.
                if (*m_time >= mission.countTime)
                {
                    mission.previousCount = mission.state.count;
                    mission.countTime = PlanChange(TimeForChange);
                }
                else
                    static_cast<void>(PlanChange(TimeForChange));
            }
            if (state.result != mission.state.result)
                mission.endTime = PlanChange(TimeForChange);
            if (!state.isHidden && !mission.appearTime.has_value())
                mission.appearTime = PlanChange(TimeForNewMission) + WritingDelay;
            mission.state = state;
        }
    }

    double MissionNoteMotion::PlanChange(double secondsToRead)
    {
        const double start = IsWanted() && m_slide >= 1.0f ? *m_time : *m_time + TimeToComeOut;
        m_lookOutEnd = std::max(m_lookOutEnd, start + secondsToRead);

        return start;
    }

    bool MissionNoteMotion::IsWanted() const noexcept
    {
        return m_isOpen || *m_time < m_lookOutEnd || *m_time < m_startTime + TimeToRead + FlightTime + TimeInCorner;
    }

    void MissionNoteMotion::Toggle() noexcept
    {
        if (!m_time.has_value())
            return;

        if (*m_time < m_startTime + TimeToRead)
            m_startTime = *m_time - TimeToRead;
        else if (IsWanted())
        {
            m_isOpen = false;
            m_lookOutEnd = LongAgo;
            m_startTime = std::min(m_startTime, *m_time - TimeToRead - FlightTime - TimeInCorner);
        }
        else
            m_isOpen = true;
    }

    const std::vector<MissionNoteMotion::Entry>& MissionNoteMotion::GetEntries() const noexcept
    {
        return m_entries;
    }

    float MissionNoteMotion::CalculateFlight() const
    {
        return Smooth((m_time.value_or(0.0) - m_startTime - TimeToRead) / FlightTime);
    }

    float MissionNoteMotion::CalculateOpening() const
    {
        return Smooth(double{m_slide});
    }

    float MissionNoteMotion::CalculateArrival() const
    {
        constexpr double ArrivalTime = 0.45; // In seconds

        return static_cast<float>(std::clamp((m_time.value_or(0.0) - m_startTime) / ArrivalTime, 0.0, 1.0));
    }
}
