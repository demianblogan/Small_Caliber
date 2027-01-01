#pragma once

#include "Editor/LevelHistory.h"
#include "Editor/LevelPainter.h"
#include "Gameplay/EnemyRanges.h"
#include "Gameplay/Level.h"

#include <glm/vec2.hpp>

#include <array>
#include <span>
#include <vector>

namespace SmallCaliber::Editor
{
    // The ranges of every kind of enemy, in the order of Gameplay::EnemyKind.
    using UsualRanges = std::span<const Gameplay::EnemyRanges>;

    // Draws around the enemies how far they see, hear and drive. Every range has its color and can be hidden.
    class RangeView
    {
    public:
        // A button that opens the list of the ranges, for the bar of the editor.
        void DrawInBar();
        [[nodiscard]] static const char* GetBarLabel() noexcept;

        // The conditions are those that are shown now, which may not be in the level yet.
        void Draw(const LevelPainter& painter, const Gameplay::Level& level, const Gameplay::SenseConditions& conditions,
                  UsualRanges usualRanges, const Selection& selection) const;

    private:
        enum class Owner
        {
            Selected,
            Everybody,
        };

        // In the order of the names in the file with the code.
        std::array<bool, 5> m_areVisible{true, true, true, true, true};
        Owner m_owner = Owner::Selected;
    };

    // Where an enemy is at home: at its place, along the route of its patrol or at the end of its way.
    [[nodiscard]] std::vector<glm::vec2> CollectPost(const Gameplay::EnemyPlace& enemy);

    // For the window of the selection. Without own ranges the enemy has the usual ones, and they are gray. Returns true if the
    // enemy was changed.
    [[nodiscard]] bool DrawRangeFields(Gameplay::EnemyPlace& enemy, UsualRanges usualRanges);
}
