#include "UI/EnemyBarsMotion.h"

#include <algorithm>

namespace SmallCaliber::UI
{
    void EnemyBarsMotion::Update(std::span<const Gameplay::GameSession::HurtEnemy> enemies, double time)
    {
        if (time < m_time)
            m_bars.clear();
        m_time = time;

        for (const Gameplay::GameSession::HurtEnemy& enemy : enemies)
        {
            auto bar = std::ranges::find(m_bars, enemy.id, &Bar::id);
            if (bar == m_bars.end())
                bar = m_bars.insert(
                    bar, Bar{.id = enemy.id, .health = enemy.fullHealth, .fullHealth = enemy.fullHealth, .losses = {}});
            if (enemy.health < bar->health)
                bar->losses.push_back(Loss{.from = enemy.health, .to = bar->health, .time = time});
            bar->place = enemy.place;
            bar->health = enemy.health;
        }

        for (Bar& bar : m_bars)
            if (!bar.endTime.has_value() && !std::ranges::contains(enemies, bar.id, &Gameplay::GameSession::HurtEnemy::id))
            {
                bar.losses.push_back(Loss{.from = 0.0f, .to = bar.health, .time = time});
                bar.health = 0.0f;
                bar.endTime = time;
            }
        std::erase_if(m_bars,
                      [time](const Bar& bar) { return bar.endTime.has_value() && time - *bar.endTime > TimeAfterEnd; });
    }

    std::span<const EnemyBarsMotion::Bar> EnemyBarsMotion::GetBars() const noexcept
    {
        return m_bars;
    }
}
