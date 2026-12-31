#include "Gameplay/WaterMotion.h"

#include <cassert>
#include <utility>

namespace SmallCaliber::Gameplay
{
    void WaterMotion::StartTick() noexcept
    {
        ++m_tickCount;
    }

    void WaterMotion::Add(Renderer::WaterPush push)
    {
        assert(m_tickCount > 0);

        push.tick = m_tickCount - 1;
        m_pushes.push_back(push);
    }

    void WaterMotion::Clear() noexcept
    {
        m_pushes.clear();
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
