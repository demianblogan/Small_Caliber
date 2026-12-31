#include "Gameplay/PuffCloud.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // The part of the speed that the air takes in a second, as an exponent.
        constexpr float AirResistance = 2.2f;

        // In meters per second, gained in each second. About the direction of the clouds, see Renderer::CalculateWind().
        constexpr glm::vec3 WindAcceleration(0.83f, 0.0f, 0.35f);
    }

    void PuffCloud::Add(const FlyingPuff& puff)
    {
        m_entries.push_back(
            Entry{.puff = puff, .previousPosition = puff.position, .previousAge = -puff.delay, .age = -puff.delay});
    }

    void PuffCloud::Update(float seconds)
    {
        for (Entry& entry : m_entries)
        {
            entry.previousAge = entry.age;
            entry.age += seconds;
        }
        std::erase_if(m_entries, [](const Entry& entry) { return entry.age >= entry.puff.lifeTime; });

        const float leftSpeed = std::exp(-AirResistance * seconds);
        for (Entry& entry : m_entries)
        {
            if (entry.age < 0.0f)
                continue;

            entry.puff.velocity = entry.puff.velocity * leftSpeed + WindAcceleration * seconds;
            entry.puff.velocity.y += entry.puff.rise * seconds;
            entry.previousPosition = entry.puff.position;
            entry.puff.position += entry.puff.velocity * seconds;
        }
    }

    void PuffCloud::Clear() noexcept
    {
        m_entries.clear();
    }

    std::size_t PuffCloud::GetCount() const noexcept
    {
        return m_entries.size();
    }

    void PuffCloud::Collect(const glm::vec3& directionToCamera, float interpolationFactor,
                            std::vector<Renderer::Puff>& puffs) const
    {
        constexpr float AppearingTime = 0.11f; // In seconds
        constexpr float GrowthPower = 2.2f;    // Fast at first, then slower and slower
        constexpr float FadingPower = 0.85f;

        puffs.clear();
        for (const Entry& entry : m_entries)
        {
            const float age = glm::mix(entry.previousAge, entry.age, interpolationFactor);
            if (age < 0.0f)
                continue;

            const float ageShare = age / entry.puff.lifeTime;
            const float growth = 1.0f - std::pow(1.0f - ageShare, GrowthPower);
            const float visibility = std::min(age / AppearingTime, 1.0f) * std::pow(1.0f - ageShare, FadingPower);
            puffs.push_back(Renderer::Puff{
                .position = glm::mix(entry.previousPosition, entry.puff.position, interpolationFactor),
                .radius = glm::mix(entry.puff.startRadius, entry.puff.endRadius, growth),
                .color = entry.puff.color,
                .opacity = entry.puff.opacity * visibility,
                .seed = entry.puff.seed,
                .age = ageShare,
            });
        }

        std::ranges::sort(puffs, {}, [&directionToCamera](const Renderer::Puff& puff)
                          { return glm::dot(puff.position, directionToCamera); });
    }
}
