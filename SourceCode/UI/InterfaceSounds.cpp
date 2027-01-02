#include "UI/InterfaceSounds.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::UI
{
    using Audio::Sound;

    void InterfaceSounds::WatchNote(const MissionNoteMotion& motion)
    {
        const float arrival = motion.CalculateArrival();
        const float opening = motion.CalculateOpening();
        const bool isLevelNew = arrival < m_arrival;
        if (isLevelNew || (m_opening == 0.0f && opening > 0.0f))
            m_sounds.push_back({.sound = Sound::NoteShown});
        else if (m_opening == 1.0f && opening < 1.0f)
            m_sounds.push_back({.sound = Sound::NoteHidden});
        m_arrival = arrival;
        m_opening = opening;

        // Missions that were over before the level has begun have a long age.
        constexpr float NewAge = 0.5f; // In seconds
        std::vector<std::string> ended;
        for (const MissionNoteMotion::Entry& entry : motion.GetEntries())
        {
            if (!entry.IsOver())
                continue;
            if (!isLevelNew && *entry.endAge < NewAge && !std::ranges::contains(m_endedMissions, entry.title))
                m_sounds.push_back({.sound = entry.isFailed ? Sound::MissionFailed : Sound::MissionCompleted});
            ended.push_back(entry.title);
        }
        m_endedMissions = std::move(ended);
    }

    void InterfaceSounds::WatchReport(const std::optional<LevelReportState>& report)
    {
        if (report.has_value())
        {
            const LevelReportState previous = m_report.value_or(LevelReportState{});
            if (!m_report.has_value())
                m_sounds.push_back({.sound = Sound::NoteShown}); // The sheet of paper
            if (previous.stampAge < 0.0f && report->stampAge >= 0.0f)
                m_sounds.push_back({.sound = Sound::Stamp});
            for (int star = previous.starCount; star < report->starCount; ++star)
            {
                // Each star sounds two halftones higher than the one before.
                m_sounds.push_back({.sound = Sound::Star, .pitch = std::exp2(static_cast<float>(star) * 2.0f / 12.0f)});
            }
            if (report->hoveredButton.has_value() && report->hoveredButton != previous.hoveredButton)
                m_sounds.push_back({.sound = Sound::Hover});
            if (report->clickedButton.has_value())
                m_sounds.push_back({.sound = Sound::Button});
        }
        m_report = report;
    }

    std::vector<Audio::SoundEvent> InterfaceSounds::Take()
    {
        return std::exchange(m_sounds, {});
    }
}
