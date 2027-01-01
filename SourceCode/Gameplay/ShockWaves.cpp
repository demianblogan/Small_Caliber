#include "Gameplay/ShockWaves.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>
#include <ranges>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // It has died away by then. In seconds.
        constexpr float BlastLifeTime = 2.0f;

        // The ring starts fast and becomes slower. The same numbers are in ShockWave.hlsli.
        float CalculateFront(float age)
        {
            constexpr float Reach = 7.5f; // In meters
            constexpr float Braking = 5.0f;

            return Reach * (1.0f - std::exp(-age * Braking));
        }
    }

    float CalculateBlastPower(const RunningBlast& blast, glm::vec2 place)
    {
        // The same numbers are in ShockWave.hlsli.
        constexpr float DistanceLoss = 0.22f; // For every meter
        constexpr float ConeEdge = 0.80f;
        constexpr float ConeCore = 0.95f;

        const glm::vec2 way = place - blast.place;
        const float distance = glm::length(way);
        const bool isCone = blast.direction != glm::vec2(0.0f);
        const float share =
            isCone ? glm::smoothstep(ConeEdge, ConeCore, glm::dot(way, blast.direction) / std::max(distance, 0.05f)) : 1.0f;

        return share * blast.power * std::exp(-distance * DistanceLoss);
    }

    void ShockWaves::Add(glm::vec2 place, float power)
    {
        m_blasts.push_back(RunningBlast{.place = place, .power = power});
    }

    void ShockWaves::AddCone(glm::vec2 place, glm::vec2 direction, float power)
    {
        m_blasts.push_back(RunningBlast{.place = place, .power = power, .direction = direction});
    }

    void ShockWaves::Update(float seconds)
    {
        for (RunningBlast& blast : m_blasts)
        {
            blast.previousAge = blast.age;
            blast.age += seconds;
            blast.previousFront = blast.front;
            blast.front = CalculateFront(blast.age);
        }
        std::erase_if(m_blasts, [](const RunningBlast& blast) { return blast.age >= BlastLifeTime; });
    }

    void ShockWaves::Clear() noexcept
    {
        m_blasts.clear();
    }

    std::span<const RunningBlast> ShockWaves::GetBlasts() const noexcept
    {
        return m_blasts;
    }

    void ShockWaves::Collect(float interpolationFactor, Renderer::Scene& scene) const
    {
        const auto convert = [interpolationFactor](const RunningBlast& ring)
        {
            return Renderer::ShockWave{.place = ring.place,
                                       .age = glm::mix(ring.previousAge, ring.age, interpolationFactor),
                                       .power = ring.power,
                                       .direction = ring.direction};
        };

        scene.blasts.assign_range(m_blasts | std::views::reverse | std::views::transform(convert));
    }
}
