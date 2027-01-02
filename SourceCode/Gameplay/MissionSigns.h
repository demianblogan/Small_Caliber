#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingGlows.h"
#include "Gameplay/Level.h"
#include "Gameplay/Missions.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/Scene.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component of a crate that a player can take.
    struct SupplyCrate
    {
        std::size_t node = 0; // The crate itself in its model. What else belongs to the thing stays behind
    };

    // The light at the places that the player has to reach. A place is a green circle as long as it counts to come there, and
    // a column of light flashes when a player has come. Where a supply crate stands, that has a yellow outline instead, and it
    // flies into the tank.
    class MissionSigns
    {
    public:
        // The things of the level must already be there.
        MissionSigns(std::span<const Mission> missions, const entt::registry& registry, const World::GroundMap& ground);

        // One tick, after the tanks have moved.
        void Update(std::span<const MissionState> states, entt::registry& registry, Physics::PhysicsWorld& physics,
                    float seconds, Core::RandomGenerator& random, FlyingGlows& glows);

        // Whether this mission ends with a crate. Otherwise it is a circle, or there is no sign at all.
        [[nodiscard]] bool HasCrate(std::size_t mission) const;

        // All crates lie where they were.
        void Reset(entt::registry& registry, Physics::PhysicsWorld& physics);

        // Moves the crates that have been taken. Call it after PoseBreakables(). The factor says how much of the time between
        // the last two ticks has passed, see Core::FixedTimestep.
        void Pose(entt::registry& registry, float interpolationFactor) const;

        // Replaces the beacons of the scene. The time of the scene and the poses must be the ones of this picture.
        void Collect(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene) const;

    private:
        struct Sign
        {
            std::size_t mission = 0;
            glm::vec3 place{0.0f};
            float radius = 0.0f;
            entt::entity crate = entt::null; // Null for a circle
            bool isShown = false;

            // Who has come, and when: the seconds since then at the last two ticks.
            bool isReached = false;
            entt::entity tank = entt::null;
            glm::vec3 tankPosition{0.0f}; // The last one, for a tank that is destroyed meanwhile
            float previousAge = 0.0f;
            float age = 0.0f;
            glm::mat4 crateStart{1.0f}; // From the axes of the node to the world
        };

        std::vector<Sign> m_signs;
    };
}
