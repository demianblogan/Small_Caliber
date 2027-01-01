#pragma once

#include "Gameplay/Missions.h"

#include <optional>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::UI
{
    // How the note with the missions moves. At the start of a level it is large in the middle, flies into the corner and
    // hides behind the left edge of the screen, and only its bookmarks can be seen. It looks out for a moment when something
    // has changed, or stays open until the player closes it.
    class MissionNoteMotion
    {
    public:
        // A mission as the note shows it. All ages are in seconds and below 0 if it will happen only soon: first the note has
        // to come out.
        struct Entry
        {
            std::string title;
            bool isAdditional = false;
            bool isFailed = false;
            int count = 0;
            int total = 0; // 0 if there is nothing to count
            std::optional<float> secondsLeft;

            float appearAge = 0.0f;
            float countAge = 0.0f; // Since the count has changed
            std::optional<float> endAge;

            [[nodiscard]] bool IsOver() const noexcept;

            // Such as "2/6" or "3:51". Empty if the mission has no number.
            [[nodiscard]] std::string FormatNumber() const;
        };

        // Called once per frame. The time is the one of the level in seconds. If it goes back or the missions are other ones,
        // a level has begun.
        void Update(std::span<const Gameplay::MissionState> missions, double time);

        // Opens the note or closes it. While it is large at the start, sends it into the corner.
        void Toggle() noexcept;

        // Only missions that the player knows.
        [[nodiscard]] const std::vector<Entry>& GetEntries() const noexcept;

        // From 0, large in the middle, to 1, in the corner.
        [[nodiscard]] float CalculateFlight() const;

        // How far the note is out: 0 if only the bookmarks are seen, 1 if all of it.
        [[nodiscard]] float CalculateOpening() const;

        // For the first moment of the level, from 0 to 1.
        [[nodiscard]] float CalculateArrival() const;

    private:
        static constexpr double LongAgo = -1000.0; // In seconds

        struct Mission
        {
            Gameplay::MissionState state;
            int previousCount = 0;
            std::optional<double> appearTime;
            double countTime = LongAgo;
            std::optional<double> endTime;
        };

        void Begin(std::span<const Gameplay::MissionState> missions, double time);
        void TakeChanges(std::span<const Gameplay::MissionState> missions);
        [[nodiscard]] bool IsWanted() const noexcept;

        // When the next change can be written: at once if the note can be seen. Lets it look out.
        [[nodiscard]] double PlanChange(double secondsToRead);

        std::vector<Mission> m_missions;
        std::vector<Entry> m_entries;
        std::optional<double> m_time;
        double m_startTime = 0.0;
        double m_lookOutEnd = LongAgo;
        bool m_isOpen = false;
        float m_slide = 1.0f; // From 0, hidden, to 1, at an even speed
    };
}
