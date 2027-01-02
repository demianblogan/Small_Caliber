#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/Plants.h"
#include "Gameplay/ShockWaves.h"
#include "Physics/PhysicsWorld.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // How far a plant is from the way it has grown.
    struct PlantShape
    {
        // Where the top leans to in the world, along X and Z. The length is the angle in radians.
        glm::vec2 lean{0.0f};
        glm::vec2 sway{0.0f}; // The same for a bush that a blast has pushed, added to the lean
        float crush = 0.0f;   // 0 is untouched, 1 is pressed flat
        float sink = 0.0f;    // How deep it is in the ground, in meters
        float fade = 0.0f;    // 0 is an ordinary crown, 1 the most transparent one

        bool operator==(const PlantShape&) const = default;
    };

    // A component of every tree and bush.
    struct Plant
    {
        PlantKind kind = PlantKind::Oak;
        PlantShape shape;
        PlantShape previousShape; // One tick earlier

        // The one that PosePlants() has shown last, unless the plant was moving.
        std::optional<PlantShape> posedShape;

        std::optional<Physics::BodyHandle> obstacle; // Of a tree

        // Of a standing tree that trembles after a blow, or of the sway of a bush. In radians per second.
        glm::vec2 leanSpeed{0.0f};

        // Only for a small tree that a tank or a shell has knocked down.
        bool isFelled = false;
        glm::vec2 fallDirection{0.0f}; // Along X and Z, length 1
        float fallSpeed = 0.0f;        // In radians per second
        float lyingTime = 0.0f;        // In seconds
    };

    // A tank has driven into a tree.
    struct TreeBlow
    {
        entt::entity tank = entt::null;
        glm::vec3 lostVelocity{0.0f}; // What the tree has taken away, in meters per second
    };

    // Called once per tick after MoveTanks(). Returns the blows of this tick.
    //
    // A big tree stops a tank, trembles and loses a few leaves, the more, the harder the blow. Every new blow does it again,
    // but not a tank that only goes on pushing. A small tree does the same while the tank is slow. A faster one loses a part
    // of its speed and pushes the tree over, which falls away from it, lies for a moment and sinks into the ground. A bush is
    // pressed down as far as the hull gets over it, and stays like that.
    std::vector<TreeBlow> MovePlants(entt::registry& registry, Physics::PhysicsWorld& physics, const World::GroundMap& ground,
                                     float seconds, Core::RandomGenerator& random, FlyingDebris& debris);

    // Called once per tick before MovePlants(). A plant that a ring of a blast reaches in this tick gets a push away from its
    // middle and loses a leaf or two when it is near.
    void PushPlants(entt::registry& registry, std::span<const RunningBlast> blasts, const World::GroundMap& ground,
                    Core::RandomGenerator& random, FlyingDebris& debris);

    // A shell has exploded. It fells the small tree that it has hit, or one right next to it.
    void FellTrees(entt::registry& registry, Physics::PhysicsWorld& physics, const ShellHit& hit,
                   const World::GroundMap& ground, Core::RandomGenerator& random, FlyingDebris& debris);

    // Called once per tick with the ways of all shells. They fly through bushes and low branches, which sway and lose leaves.
    void BrushPlants(entt::registry& registry, std::span<const ShellWay> ways, const World::GroundMap& ground,
                     Core::RandomGenerator& random, FlyingDebris& debris);

    // Called once per tick after MovePlants(). The crown of a big tree becomes half transparent while it is between a
    // tank and the camera.
    void FadeCrowns(entt::registry& registry, const glm::vec3& cameraPosition, float seconds);

    // Poses every plant for the picture. The factor says how much of the time between the last two ticks has passed, see
    // Core::FixedTimestep.
    void PosePlants(entt::registry& registry, float interpolationFactor);

    // All plants stand again as at the start of the level.
    void ResetPlants(entt::registry& registry, Physics::PhysicsWorld& physics);
}
