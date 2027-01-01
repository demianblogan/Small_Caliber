#pragma once

#include "Gameplay/GameSession.h"

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::UI
{
    // Remembers what has happened to the armor of the enemies, so that it can be shown moving. A bar appears with the first
    // hit.
    class EnemyBarsMotion
    {
    public:
        // How long a bar is still seen after the end of its enemy, in seconds.
        static constexpr double TimeAfterEnd = 0.7;

        // A part of the armor that is gone. Both ends are health.
        struct Loss
        {
            float from = 0.0f;
            float to = 0.0f; // More than from
            double time = 0.0;
        };

        struct Bar
        {
            std::uint32_t id = 0;
            glm::vec3 place{0.0f}; // In the world
            float health = 0.0f;
            float fullHealth = 0.0f;
            std::vector<Loss> losses; // The newest one is the last, there is always one
            std::optional<double> endTime;
        };

        // Called once per frame. The time is the one of the level, in seconds: when it goes back, the level has begun again.
        void Update(std::span<const Gameplay::GameSession::HurtEnemy> enemies, double time);

        [[nodiscard]] std::span<const Bar> GetBars() const noexcept;

    private:
        std::vector<Bar> m_bars;
        double m_time = 0.0;
    };
}
