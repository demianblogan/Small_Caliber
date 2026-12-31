#pragma once

#include "Renderer/Puff.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A puff of dust or smoke that flies, grows and melts away.
    struct FlyingPuff
    {
        glm::vec3 position{0.0f};
        glm::vec3 velocity{0.0f}; // In meters per second
        float startRadius = 0.3f; // In meters
        float endRadius = 1.0f;
        float lifeTime = 1.0f; // In seconds
        glm::vec3 color{1.0f}; // In linear numbers
        float opacity = 1.0f;
        float seed = 0.0f;  // See Renderer::Puff
        float rise = 0.0f;  // In meters per second, gained in each second: warm smoke rises, dust sinks
        float delay = 0.0f; // In seconds: so long it waits and is not seen
    };

    // All puffs of a level. They are only seen and change nothing in the game.
    class PuffCloud
    {
    public:
        void Add(const FlyingPuff& puff);

        // One tick: the air stops the puffs, and the wind carries them away. Those whose time is over disappear.
        void Update(float seconds);

        void Clear() noexcept;

        [[nodiscard]] std::size_t GetCount() const noexcept;

        // Replaces the list by the puffs as they are between the last two ticks, see Core::FixedTimestep. The farthest ones
        // come first, because the nearer ones have to be drawn over them. The direction leads to the camera.
        void Collect(const glm::vec3& directionToCamera, float interpolationFactor, std::vector<Renderer::Puff>& puffs) const;

    private:
        struct Entry
        {
            FlyingPuff puff;
            glm::vec3 previousPosition{0.0f}; // One tick earlier
            float previousAge = 0.0f;         // In seconds
            float age = 0.0f;
        };

        std::vector<Entry> m_entries;
    };
}
