#pragma once

#include "Renderer/Scene.h"
#include "Renderer/WaterPush.h"

#include <cstdint>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Collects what pushes the water until the renderer takes it. The waves themselves run on the video card, see
    // Renderer::WaterSurface: they are only seen and change nothing in the game.
    class WaterMotion
    {
    public:
        // Before the pushes of a tick.
        void StartTick();

        // The tick of the push is filled in here. With a delay it comes so many ticks later.
        void Add(Renderer::WaterPush push, int delay = 0);

        // The water is calm again.
        void Clear() noexcept;

        [[nodiscard]] const std::vector<Renderer::WaterPush>& GetPushes() const noexcept;

        // Hands over everything that has come since the last call.
        void Take(Renderer::Scene& scene);

    private:
        struct Waiting
        {
            Renderer::WaterPush push;
            int ticks = 0;
        };

        std::vector<Renderer::WaterPush> m_pushes;
        std::vector<Waiting> m_waiting;
        std::uint32_t m_tickCount = 0;
        bool m_isErased = true;
    };
}
