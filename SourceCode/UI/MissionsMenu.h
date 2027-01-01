#pragma once

#include "Gameplay/Missions.h"

#include <span>
#include <vector>

namespace SmallCaliber::UI
{
    // The menu of the developer console that shows missions of every kind on the note, without a level that has them: with
    // a number, with a time, with a long text, and one that appears later.
    class MissionsMenu
    {
    public:
        // Called inside of a menu bar.
        void Draw();

        // Lets the time of the example run, also while the console is hidden.
        void Update(float seconds);

        // Shown instead of the missions of the level. Empty if the example is off.
        [[nodiscard]] std::span<const Gameplay::MissionState> GetExample() const noexcept;

    private:
        // Goes one step further in the first open mission of this kind.
        void Advance(bool isAdditional);
        void Fail();

        std::vector<Gameplay::MissionState> m_example;
    };
}
