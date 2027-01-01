#include "Gameplay/HitShock.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    void HitShock::Add(float lostHealth) noexcept
    {
        // 10, a usual shell, is clearly seen, and 25, the strongest one, is as strong as possible.
        constexpr float SmallestHit = 0.4f;
        constexpr float ShareOfHealth = 0.025f;

        m_strength = std::min(m_strength + SmallestHit + lostHealth * ShareOfHealth, 1.0f);
    }

    void HitShock::Update(float seconds)
    {
        constexpr float FadeTime = 0.28f;      // In seconds: two thirds are gone then
        constexpr float SmallestShare = 0.01f; // Nobody sees less

        m_previousStrength = m_strength;
        m_strength *= std::exp(-seconds / FadeTime);
        if (m_strength < SmallestShare)
            m_strength = 0.0f;
    }

    void HitShock::Clear() noexcept
    {
        m_previousStrength = 0.0f;
        m_strength = 0.0f;
    }

    float HitShock::GetStrength(float interpolationFactor) const
    {
        return glm::mix(m_previousStrength, m_strength, interpolationFactor);
    }
}
