#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/LevelItems.h"

#include <cstddef>
#include <vector>

namespace SmallCaliber::Editor
{
    using Selection = std::vector<Gameplay::LevelItem>;

    // All states of a level since the editor was opened. A level is small, so every state is a whole one: whatever a tool
    // changes, it can be undone.
    class LevelHistory
    {
    public:
        // Forgets everything before.
        void Start(Gameplay::Level level);

        // There must have been a start.
        [[nodiscard]] const Gameplay::Level& GetLevel() const;

        // The level after a change, and what was selected before and after it. What was undone before is gone then.
        void Add(Gameplay::Level level, Selection before, Selection after);

        // The texts are not changed in the editor, but another program may write their file. All states get the new ones, so
        // undoing never brings back the old ones.
        void ReplaceTexts(const Gameplay::LevelTexts& texts);

        [[nodiscard]] bool CanUndo() const noexcept;
        [[nodiscard]] bool CanRedo() const noexcept;

        // Return what is selected now. There must be something to undo or to redo.
        Selection Undo();
        Selection Redo();

        // True once after the level has become another one: it has to be built again then.
        [[nodiscard]] bool TakeChange() noexcept;

    private:
        struct State
        {
            Gameplay::Level level;

            // Around the change that has led here.
            Selection before;
            Selection after;
        };

        std::vector<State> m_states;
        std::size_t m_current = 0;
        bool m_isChanged = false;
    };
}
