#include "Gameplay/WaterMotion.h"

#include <cassert>
#include <utility>

namespace SmallCaliber::Gameplay
{
    void WaterMotion::StartTick()
    {
        ++m_tickCount;
        for (Waiting& waiting : m_waiting)
            if (--waiting.ticks == 0)
                Add(waiting.push);
        std::erase_if(m_waiting, [](const Waiting& waiting) { return waiting.ticks == 0; });
    }

    void WaterMotion::Add(Renderer::WaterPush push, int delay)
    {
        if (delay > 0)
        {
            m_waiting.push_back(Waiting{.push = push, .ticks = delay});
            return;
        }

        assert(m_tickCount > 0);

        push.tick = m_tickCount - 1;
        m_pushes.push_back(push);
    }

    void WaterMotion::Clear() noexcept
    {
        m_pushes.clear();
        m_waiting.clear();
        m_tickCount = 0;
        m_isErased = true;
    }

    const std::vector<Renderer::WaterPush>& WaterMotion::GetPushes() const noexcept
    {
        return m_pushes;
    }

    void WaterMotion::Take(Renderer::Scene& scene)
    {
        // The old list goes back and keeps its memory.
        scene.newWaterPushes.clear();
        std::swap(scene.newWaterPushes, m_pushes);
        scene.newWaterTickCount = std::exchange(m_tickCount, 0u);
        scene.isWaterErased = std::exchange(m_isErased, false);
    }
}
