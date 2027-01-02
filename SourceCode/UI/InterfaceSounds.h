#pragma once

#include "Audio/Sound.h"
#include "UI/LevelReport.h"
#include "UI/MissionNoteMotion.h"

#include <optional>
#include <string>
#include <vector>

namespace SmallCaliber::UI
{
    // Lets the note with the missions and the report be heard. It watches how they move from frame to frame.
    class InterfaceSounds
    {
    public:
        // Once per frame, after the note has been updated.
        void WatchNote(const MissionNoteMotion& motion);

        // Once per frame, empty while there is no report.
        void WatchReport(const std::optional<LevelReportState>& report);

        // Everything since the last call.
        [[nodiscard]] std::vector<Audio::SoundEvent> Take();

    private:
        std::vector<Audio::SoundEvent> m_sounds;

        // As they were in the last frame.
        float m_arrival = 1.0f;
        float m_opening = 0.0f;
        std::vector<std::string> m_endedMissions;
        std::optional<LevelReportState> m_report;
    };
}
