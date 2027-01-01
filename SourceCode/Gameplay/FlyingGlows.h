#pragma once

#include "Renderer/Glow.h"
#include "Renderer/Scene.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A flame or a spark that lives for a moment.
    struct FlyingGlow
    {
        Renderer::Glow::Kind kind = Renderer::Glow::Kind::Ball;
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f}; // In meters per second

        // For a tail or a tongue, with the length 1. Zero if it points where it flies.
        glm::vec3 direction{0.0f};

        // Half of its length at the start and at the end, in meters, and its width as a part of the length.
        float startSize = 0.5f;
        float endSize = 0.5f;
        float widthShare = 1.0f;

        glm::vec3 color{1.0f}; // In linear numbers, may be brighter than 1
        float opacity = 1.0f;
        float lifeTime = 0.1f;      // In seconds
        float airResistance = 0.0f; // The part of the speed that is lost in a second, as an exponent
        float fall = 0.0f;          // In meters per second, gained in each second
        float seed = 0.0f;          // See Renderer::Glow
        float delay = 0.0f;         // In seconds: so long it waits and is not seen
    };

    // A light that goes out.
    struct FadingLamp
    {
        Renderer::Lamp lamp;
        float lifeTime = 0.1f; // In seconds
    };

    // All flames and sparks of a level and their light. They are only seen and change nothing in the game.
    class FlyingGlows
    {
    public:
        void Add(const FlyingGlow& glow);
        void AddLamp(const FadingLamp& lamp);

        // One tick. What has burnt out disappears.
        void Update(float seconds);

        void Clear() noexcept;

        [[nodiscard]] std::size_t GetCount() const noexcept;

        // Adds the glows and replaces the lamps as they are between the last two ticks, see Core::FixedTimestep. The newest
        // lamps come first: the renderer shows only some of them.
        void Collect(float interpolationFactor, Renderer::Scene& scene) const;

    private:
        struct Entry
        {
            FlyingGlow glow;
            glm::vec3 previousPosition{0.0f}; // One tick earlier
            float previousAge = 0.0f;         // In seconds
            float age = 0.0f;
        };

        struct LampEntry
        {
            FadingLamp lamp;
            float previousAge = 0.0f; // In seconds
            float age = 0.0f;
        };

        std::vector<Entry> m_entries;
        std::vector<LampEntry> m_lamps;
    };
}
