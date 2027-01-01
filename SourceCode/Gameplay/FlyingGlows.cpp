#include "Gameplay/FlyingGlows.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <cmath>
#include <ranges>

namespace SmallCaliber::Gameplay
{
    void FlyingGlows::Add(const FlyingGlow& glow)
    {
        m_entries.push_back(
            Entry{.glow = glow, .previousPosition = glow.position, .previousAge = -glow.delay, .age = -glow.delay});
    }

    void FlyingGlows::AddLamp(const FadingLamp& lamp)
    {
        m_lamps.push_back(LampEntry{.lamp = lamp});
    }

    void FlyingGlows::Update(float seconds)
    {
        for (Entry& entry : m_entries)
        {
            FlyingGlow& glow = entry.glow;
            entry.previousAge = entry.age;
            entry.age += seconds;
            if (entry.age < 0.0f)
                continue;

            glow.velocity *= std::exp(-glow.airResistance * seconds);
            glow.velocity.y -= glow.fall * seconds;
            entry.previousPosition = glow.position;
            glow.position += glow.velocity * seconds;
        }
        std::erase_if(m_entries, [](const Entry& entry) { return entry.age >= entry.glow.lifeTime; });

        for (LampEntry& entry : m_lamps)
        {
            entry.previousAge = entry.age;
            entry.age += seconds;
        }
        std::erase_if(m_lamps, [](const LampEntry& entry) { return entry.age >= entry.lamp.lifeTime; });
    }

    void FlyingGlows::Clear() noexcept
    {
        m_entries.clear();
        m_lamps.clear();
    }

    std::size_t FlyingGlows::GetCount() const noexcept
    {
        return m_entries.size();
    }

    void FlyingGlows::Collect(float interpolationFactor, Renderer::Scene& scene) const
    {
        constexpr float MinSpeed = 0.01f; // In meters per second. Below it a spark has no direction
        constexpr glm::vec3 Up(0.0f, 1.0f, 0.0f);

        for (const Entry& entry : m_entries)
        {
            const FlyingGlow& glow = entry.glow;
            const float age = glm::mix(entry.previousAge, entry.age, interpolationFactor) / glow.lifeTime;
            if (age < 0.0f)
                continue;

            const float size = glm::mix(glow.startSize, glow.endSize, age);

            glm::vec3 direction = glow.direction;
            if (direction == glm::vec3(0.0f))
                direction = glm::length(glow.velocity) > MinSpeed ? glm::normalize(glow.velocity) : Up;

            scene.glows.push_back(Renderer::Glow{
                .position = glm::mix(entry.previousPosition, glow.position, interpolationFactor),
                .halfLength = size,
                .direction = direction,
                .halfWidth = size * glow.widthShare,
                .color = glow.color,
                .opacity = glow.opacity * (1.0f - age * age), // Bright for most of its time
                .kind = glow.kind,
                .seed = glow.seed,
                .age = age,
            });
        }

        scene.lamps.clear();
        for (const LampEntry& entry : m_lamps | std::views::reverse)
        {
            const float age = glm::mix(entry.previousAge, entry.age, interpolationFactor) / entry.lamp.lifeTime;
            scene.lamps.push_back(
                Renderer::Lamp{.position = entry.lamp.lamp.position, .color = entry.lamp.lamp.color * (1.0f - age)});
        }
    }
}
