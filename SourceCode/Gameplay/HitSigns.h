#pragma once

#include <glm/vec3.hpp>

#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A shell of a player has hurt an enemy.
    struct HitSign
    {
        glm::vec3 place{0.0f}; // The middle of the enemy
        float lostHealth = 0.0f;
        bool isDestroyed = false;
        double time = 0.0; // Since the start of the level, in seconds
    };

    // The last hits, which the aim and the numbers of the damage show.
    class HitSigns
    {
    public:
        // In the order of the time. Forgets the signs that are too old to be seen.
        void Add(const HitSign& sign);

        void Clear() noexcept;

        // The newest one is the last.
        [[nodiscard]] std::span<const HitSign> GetAll() const noexcept;

    private:
        std::vector<HitSign> m_signs;
    };
}
