#include "UI/ArmorBarMotion.h"

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::UI
{
    namespace
    {
        float CalculateFill(float armor, int cell)
        {
            return std::clamp(armor / ArmorBarMotion::CellArmor - static_cast<float>(cell), 0.0f, 1.0f);
        }
    }

    void ArmorBarMotion::Update(float armor, double time)
    {
        constexpr float Gravity = 900.0f; // In pixels per second²

        const double previousTime = std::exchange(m_time, time).value_or(time + 1.0);
        if (time < previousTime)
        {
            m_armor = armor;
            m_hitAge = LongAgo;
            m_repairAge = LongAgo;
            m_lostPieces.clear();
            m_shards.clear();
            return;
        }

        const auto seconds = static_cast<float>(time - previousTime);
        m_hitAge += seconds;
        m_repairAge += seconds;
        for (LostPiece& piece : m_lostPieces)
            piece.age += seconds;
        std::erase_if(m_lostPieces, [](const LostPiece& piece) { return piece.age >= PieceLife; });
        for (Shard& shard : m_shards)
        {
            shard.age += seconds;
            if (shard.age < 0.0f)
                continue;
            shard.velocity.y += Gravity * seconds;
            shard.position += shard.velocity * seconds;
            shard.angle += shard.spin * seconds;
        }
        std::erase_if(m_shards, [](const Shard& shard) { return shard.age >= shard.life; });

        if (armor < m_armor)
            LosePieces(armor);
        else if (armor > m_armor)
        {
            m_armorBeforeRepair = m_armor;
            m_repairAge = 0.0f;
        }
        m_armor = armor;
        UpdateFall(seconds);
    }

    void ArmorBarMotion::UpdateFall(float seconds)
    {
        // All in seconds. The last piece breaks before the bar falls.
        constexpr float Delay = 0.8f;
        constexpr float FallTime = 0.5f;

        const bool isFalling = m_armor <= 0.0f;
        if (isFalling && m_hitAge < Delay)
            return;

        const float step = seconds / FallTime;
        m_fallTime = std::clamp(m_fallTime + (isFalling ? step : -step), 0.0f, 1.0f);
    }

    float ArmorBarMotion::CalculateFall() const noexcept
    {
        // Falls faster and faster, like a thing that has come loose. On its way back it slows down.
        return m_fallTime * m_fallTime;
    }

    void ArmorBarMotion::LosePieces(float armor)
    {
        constexpr int ShardsPerPiece = 9;
        constexpr float Delay = 0.1f; // In seconds. The piece flashes before it breaks

        m_hitAge = 0.0f;
        m_hitPower = (m_armor - armor) / CellArmor;
        m_repairAge = LongAgo;
        for (int cell = 0; cell < CellCount; ++cell)
        {
            const float start = CalculateFill(armor, cell);
            const float end = CalculateFill(m_armor, cell);
            if (end <= start)
                continue;

            m_lostPieces.push_back(LostPiece{.cell = cell, .start = start, .end = end});
            for (int number = 0; number < ShardsPerPiece; ++number)
                m_shards.push_back(Shard{
                    .position = glm::vec2(static_cast<float>(cell) * CellPitch + m_random.Generate(start, end) * CellWidth,
                                          m_random.Generate(0.0f, CellHeight)),
                    .velocity = glm::vec2(m_random.Generate(-130.0f, 130.0f), m_random.Generate(-300.0f, -60.0f)),
                    .angle = m_random.Generate(0.0f, glm::two_pi<float>()),
                    .spin = m_random.Generate(-9.0f, 9.0f),
                    .radius = m_random.Generate(4.0f, 9.0f),
                    .age = -Delay,
                    .life = m_random.Generate(0.55f, 0.95f),
                    .cornerCount = m_random.Generate(0.0f, 1.0f) < 0.5f ? 3 : 4,
                });
        }
    }

    float ArmorBarMotion::GetArmor() const noexcept
    {
        return m_armor;
    }

    std::array<ArmorBarMotion::Cell, ArmorBarMotion::CellCount> ArmorBarMotion::FindCells() const
    {
        constexpr float FillTime = 0.22f; // Of a cell, in seconds
        constexpr float TimeBetweenCells = 0.13f;

        std::array<Cell, CellCount> cells;
        const int firstRepaired = static_cast<int>(m_armorBeforeRepair / CellArmor);
        for (int index = 0; index < CellCount; ++index)
        {
            Cell& cell = cells[static_cast<std::size_t>(index)];
            cell.fill = CalculateFill(m_armor, index);
            if (index < firstRepaired || m_repairAge >= LongAgo)
                continue;

            const float start = TimeBetweenCells * static_cast<float>(index - firstRepaired);
            const float share = std::clamp((m_repairAge - start) / FillTime, 0.0f, 1.0f);
            const float previousFill = CalculateFill(m_armorBeforeRepair, index);
            if (cell.fill > previousFill)
                cell.jump = std::sin(share * glm::pi<float>());
            cell.fill = glm::mix(previousFill, cell.fill, share);
        }

        return cells;
    }

    std::span<const ArmorBarMotion::LostPiece> ArmorBarMotion::GetLostPieces() const noexcept
    {
        return m_lostPieces;
    }

    std::span<const ArmorBarMotion::Shard> ArmorBarMotion::GetShards() const noexcept
    {
        return m_shards;
    }

    float ArmorBarMotion::GetHitAge() const noexcept
    {
        return m_hitAge;
    }

    float ArmorBarMotion::GetHitPower() const noexcept
    {
        return m_hitPower;
    }

    bool ArmorBarMotion::IsLow() const noexcept
    {
        constexpr float LowArmor = 30.0f; // The tank becomes slow, see Gameplay::TankDamage

        return m_armor <= LowArmor;
    }

    float ArmorBarMotion::CalculatePulse() const
    {
        constexpr double Speed = 5.0; // In radians per second

        if (!IsLow() || m_armor <= 0.0f)
            return 0.0f;

        return 0.5f + 0.5f * static_cast<float>(std::sin(m_time.value_or(0.0) * Speed));
    }
}
