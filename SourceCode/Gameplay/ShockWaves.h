#pragma once

#include "Renderer/Scene.h"

#include <glm/vec2.hpp>

#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A blast in this tick, for everything that it reaches.
    struct RunningBlast
    {
        glm::vec2 place{0.0f}; // Of its middle, X and Z
        float power = 1.0f;
        glm::vec2 direction{0.0f}; // See Renderer::ShockWave

        // The distance of the ring from the middle after the last two ticks, in meters. What lies between them is hit now.
        float previousFront = 0.0f;
        float front = 0.0f;
        float age = 0.0f; // In seconds
        float previousAge = 0.0f;
    };

    // How strong a blast is at a place, X and Z.
    [[nodiscard]] float CalculateBlastPower(const RunningBlast& blast, glm::vec2 place);

    // The blasts of a level that run over the ground. They only move what is seen: grass and plants.
    class ShockWaves
    {
    public:
        // The power is 1 for the explosion of a shell.
        void Add(glm::vec2 place, float power);

        // A cone before a barrel. The direction has the length 1.
        void AddCone(glm::vec2 place, glm::vec2 direction, float power);

        // One tick.
        void Update(float seconds);

        void Clear() noexcept;

        [[nodiscard]] std::span<const RunningBlast> GetBlasts() const noexcept;

        // Replaces the rings of the scene by those between the last two ticks, see Core::FixedTimestep. The newest ones come
        // first: the renderer shows only some of them.
        void Collect(float interpolationFactor, Renderer::Scene& scene) const;

    private:
        std::vector<RunningBlast> m_blasts;
    };
}
