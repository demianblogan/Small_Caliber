#pragma once

#include "Physics/PhysicsWorld.h"
#include "Renderer/Scene.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // What comes out of a barrel. In meters and seconds.
    struct Shell
    {
        glm::vec3 position{0.0f};
        glm::vec3 direction{0.0f, 0.0f, -1.0f}; // Along the ground, with the length 1
        float speed = 40.0f;
        float range = 20.0f; // How far it flies if it hits nothing
        Physics::BodyHandle shooter;
        std::vector<Physics::BodyHandle> passedBodies; // It flies through them, see FindPassedBodies()
    };

    // Where a shell has ended in this tick.
    struct ShellHit
    {
        glm::vec3 position{0.0f};
        glm::vec3 direction{0.0f, 0.0f, -1.0f}; // Of the shell, along the ground, with the length 1
        glm::vec3 side{0.0f, 1.0f, 0.0f};       // Where the side that was hit looks
        Physics::BodyHandle body;               // Empty if it was the ground
        Physics::BodyHandle shooter;
    };

    // How far a shell has got in one tick.
    struct ShellWay
    {
        glm::vec3 from{0.0f};
        glm::vec3 to{0.0f};
    };

    // All shells of a level. A shell flies straight at the height of the barrel. On the last part of its way it falls, so that
    // it reaches the ground at the end of its range.
    class FlyingShells
    {
    public:
        void Fire(const Shell& shell);

        // One tick. A shell that hits something ends there, and disappears one tick later: until then the picture shows how it
        // gets there. Returns the hits.
        std::vector<ShellHit> Update(const Physics::PhysicsWorld& physics, float seconds);

        // Of the last tick.
        [[nodiscard]] std::vector<ShellWay> GetWays() const;

        void Clear() noexcept;

        [[nodiscard]] std::size_t GetCount() const noexcept;

        // Adds the shells and the glow behind them as they are between the last two ticks, see Core::FixedTimestep.
        void Collect(Renderer::ModelHandle model, float interpolationFactor, Renderer::Scene& scene) const;

    private:
        struct Entry
        {
            Shell shell;
            std::uint32_t id = 0;

            // From the barrel, in meters, after the last two ticks.
            float previousWay = 0.0f;
            float way = 0.0f;

            bool isOver = false;
        };

        std::vector<Entry> m_entries;
        std::uint32_t m_firedCount = 0;
    };
}
