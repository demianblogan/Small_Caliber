#pragma once

#include <cmath>

namespace SmallCaliber::Gameplay
{
    // Says how many small things, such as puffs of dust, come in a tick. Often less than one is due: what is left over waits
    // for the next ticks.
    class Emitter
    {
    public:
        int Release(float countPerSecond, float seconds)
        {
            m_due += countPerSecond * seconds;
            const float count = std::floor(m_due);
            m_due -= count;

            return static_cast<int>(count);
        }

    private:
        float m_due = 0.0f;
    };
}
