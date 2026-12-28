#include "Gameplay/SurfaceMarks.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    void SurfaceMarks::Add(const MovingMark& mark)
    {
        m_entries.push_back(Entry{.mark = mark, .previousPlace = mark.place});
    }

    void SurfaceMarks::Update(float seconds)
    {
        // The part of the speed that the water takes in a second, as an exponent.
        constexpr float WaterResistance = 2.4f;

        for (Entry& entry : m_entries)
        {
            entry.previousAge = entry.age;
            entry.age += seconds;
        }
        std::erase_if(m_entries, [](const Entry& entry) { return entry.age >= entry.mark.lifeTime; });

        const float leftSpeed = std::exp(-WaterResistance * seconds);
        for (Entry& entry : m_entries)
        {
            entry.previousPlace = entry.mark.place;
            entry.mark.velocity *= leftSpeed;
            entry.mark.place += (entry.mark.velocity + entry.mark.current) * seconds;
        }
    }

    void SurfaceMarks::Clear() noexcept
    {
        m_entries.clear();
    }

    std::size_t SurfaceMarks::GetCount() const noexcept
    {
        return m_entries.size();
    }

    void SurfaceMarks::Collect(float interpolationFactor, std::vector<Renderer::SurfaceMark>& marks) const
    {
        constexpr float AppearingTime = 0.10f; // In seconds
        constexpr float GrowthPower = 1.8f;    // Fast at first, then slower and slower

        marks.clear();
        for (const Entry& entry : m_entries)
        {
            const MovingMark& mark = entry.mark;
            const float age = glm::mix(entry.previousAge, entry.age, interpolationFactor);
            const float ageShare = age / mark.lifeTime;
            const float growth = 1.0f - std::pow(1.0f - ageShare, GrowthPower);
            marks.push_back(Renderer::SurfaceMark{
                .place = glm::mix(entry.previousPlace, mark.place, interpolationFactor),
                .halfSize = glm::mix(mark.startHalfSize, mark.endHalfSize, growth),
                .heading = mark.heading,
                .opacity = mark.opacity * std::min(age / AppearingTime, 1.0f),
                .seed = mark.seed,
                .age = ageShare,
                .kind = mark.kind,
            });
        }
    }
}
