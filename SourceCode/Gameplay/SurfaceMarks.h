#pragma once

#include "Renderer/SurfaceMark.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A mark that moves and grows until its time is over.
    struct MovingMark
    {
        Renderer::SurfaceMark::Kind kind = Renderer::SurfaceMark::Kind::Foam;
        glm::vec2 place{0.0f};         // X and Z
        glm::vec2 velocity{0.0f};      // In meters per second. The water stops it soon
        glm::vec2 current{0.0f};       // The same, but it stays
        glm::vec2 startHalfSize{0.1f}; // In meters
        glm::vec2 endHalfSize{0.1f};
        float lifeTime = 1.0f; // In seconds
        float heading = 0.0f;  // In radians
        float opacity = 1.0f;
        float seed = 0.0f; // See Renderer::SurfaceMark
    };

    // All marks of a level. They are only seen and change nothing in the game.
    class SurfaceMarks
    {
    public:
        void Add(const MovingMark& mark);

        // One tick.
        void Update(float seconds);

        void Clear() noexcept;

        [[nodiscard]] std::size_t GetCount() const noexcept;

        // Replaces the list by the marks as they are between the last two ticks, see Core::FixedTimestep.
        void Collect(float interpolationFactor, std::vector<Renderer::SurfaceMark>& marks) const;

    private:
        struct Entry
        {
            MovingMark mark;
            glm::vec2 previousPlace{0.0f}; // One tick earlier
            float previousAge = 0.0f;      // In seconds
            float age = 0.0f;
        };

        std::vector<Entry> m_entries;
    };
}
