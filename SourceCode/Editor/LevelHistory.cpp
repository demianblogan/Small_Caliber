#include "Editor/LevelHistory.h"

#include <cassert>
#include <utility>

namespace SmallCaliber::Editor
{
    void LevelHistory::Start(Gameplay::Level level)
    {
        m_states.clear();
        m_states.push_back(State{.level = std::move(level), .before = {}, .after = {}});
        m_current = 0;
        m_isChanged = false;
    }

    const Gameplay::Level& LevelHistory::GetLevel() const
    {
        assert(!m_states.empty());

        return m_states[m_current].level;
    }

    void LevelHistory::Add(Gameplay::Level level, Selection before, Selection after)
    {
        constexpr std::size_t MaxStateCount = 500; // Some megabytes

        assert(!m_states.empty());

        m_states.resize(m_current + 1);
        m_states.push_back(State{.level = std::move(level), .before = std::move(before), .after = std::move(after)});
        if (m_states.size() > MaxStateCount)
            m_states.erase(m_states.begin());
        m_current = m_states.size() - 1;
        m_isChanged = true;
    }

    void LevelHistory::ReplaceTexts(const Gameplay::LevelTexts& texts)
    {
        for (State& state : m_states)
            state.level.texts = texts;
        m_isChanged = true;
    }

    bool LevelHistory::CanUndo() const noexcept
    {
        return m_current > 0;
    }

    bool LevelHistory::CanRedo() const noexcept
    {
        return m_current + 1 < m_states.size();
    }

    Selection LevelHistory::Undo()
    {
        assert(CanUndo());

        m_isChanged = true;

        return m_states[m_current--].before;
    }

    Selection LevelHistory::Redo()
    {
        assert(CanRedo());

        m_isChanged = true;

        return m_states[++m_current].after;
    }

    bool LevelHistory::TakeChange() noexcept
    {
        return std::exchange(m_isChanged, false);
    }
}
