#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/RollingBale.h"
#include "Gameplay/RollingBarrel.h"
#include "Gameplay/TankHulls.h"
#include "Gameplay/TumblingPiece.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A thing that breaks consists of parts, one for every node of its model, in the same order.
    struct BreakablePart
    {
        enum class Kind
        {
            Board,    // Flies away as soon as a tank touches the thing
            Separate, // Only when the hull itself runs into this part: it stands or lies on its own
            Barrel,   // Falls and rolls away
            Bale,     // Rolls in front of the tank, a shell tears it
            Heap,     // Hidden in the bale until it is torn, then all that is left of it
            Soft,     // Is pressed flat
            Fixed,    // Always stays
        };

        Kind kind = Kind::Board;
        glm::mat4 transform{1.0f}; // From the axes of the node to those of the model

        // Of the box around it, in the axes of the node.
        glm::vec3 middle{0.0f};
        glm::vec3 halfSize{0.0f};
    };

    // The names of the nodes tell the kinds, see Tools/Props/MakeProps.py.
    [[nodiscard]] std::vector<BreakablePart> FindBreakableParts(const Renderer::ModelData& model);

    // How a thing looks when it breaks.
    struct Breakage
    {
        glm::vec3 splinterColor{1.0f}; // In linear numbers
        int splinterCount = 0;         // For every part
        float flatShare = 1.0f;        // What is left of the height of a soft part

        // Above 0 it is a barrier: tanks do not break it, but so many shells do. Everything else falls apart at the first one.
        int hitsToBreak = 0;
    };

    // A component of a thing that breaks.
    struct Breakable
    {
        // How a loose part looks at a tick.
        struct State
        {
            glm::vec3 position{0.0f}; // Of its middle, in the world
            glm::quat rotation = glm::identity<glm::quat>();
            float flatness = 1.0f; // Its height as a part of the whole one
            float collapse = 0.0f; // Of a soft part or a torn bale, from 0 to 1
        };

        struct Piece
        {
            BreakablePart part;
            bool isLoose = false;
            bool isPressed = false; // A tank has driven over it

            // In the world, only for a loose one of the right kind.
            TumblingPiece motion;
            RollingBarrel barrel;
            RollingBale bale;
            glm::vec2 fallDirection{0.0f}; // Of a soft part

            State state;
            State previousState; // One tick earlier
        };

        Breakage breakage;
        std::vector<Piece> pieces;
        int hitCount = 0; // The shells that have hit it directly

        // A rectangle around everything that breaks together, in the axes of the model along X and Z. Without a size there is
        // no such part.
        glm::vec2 touchMiddle{0.0f};
        glm::vec2 touchHalfSize{0.0f};
        float reach = 0.0f; // From the origin to the farthest part
    };

    [[nodiscard]] Breakable CreateBreakable(std::span<const BreakablePart> parts, const Breakage& breakage);

    // Whether a tank has touched it, or enough shells have hit a barrier. A fence that has lost only a post counts as whole.
    [[nodiscard]] bool IsBroken(const Breakable& thing);

    // Where shells meet a thing that does not stop tanks, for the component Solid. Empty for a single post.
    [[nodiscard]] std::optional<Physics::Box> FindTarget(const Breakable& thing, const World::Placement& placement);

    // The boxes around all bales that have been pushed and are still whole. They break and press down what they roll over.
    [[nodiscard]] std::vector<Hull> CollectRollingBales(const entt::registry& registry);

    // One tick. A tank breaks everything but barriers that its hull touches: boards fly away, bounce off rocks and walls and
    // stay on the ground, barrels and bales roll, and soft things collapse. The tank does not feel it, and shells do not meet
    // a broken thing any more. Rolling bales break light things, too, but every one slows them down, and they push other
    // bales. Call it after the tanks have moved.
    void BreakThings(entt::registry& registry, Physics::PhysicsWorld& physics, const World::GroundMap& ground, float seconds,
                     Core::RandomGenerator& random, FlyingDebris& debris);

    // A shell has exploded. The thing that it has hit falls apart, and so do light ones right next to it. A barrier loses only
    // its highest part there until it has got enough hits; then nothing stops tanks there any more.
    void HitThings(entt::registry& registry, Physics::PhysicsWorld& physics, const ShellHit& hit,
                   Core::RandomGenerator& random, FlyingDebris& debris);

    // Poses the broken things for the picture. The factor says how much of the time between the last two ticks has passed,
    // see Core::FixedTimestep.
    void PoseBreakables(entt::registry& registry, float interpolationFactor);

    // Everything is whole again.
    void ResetBreakables(entt::registry& registry, Physics::PhysicsWorld& physics);
}
