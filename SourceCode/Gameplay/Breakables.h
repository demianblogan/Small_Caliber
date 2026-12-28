#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/RollingBarrel.h"
#include "Gameplay/TumblingPiece.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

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
    };

    // A component of a thing that a tank breaks.
    struct Breakable
    {
        // How a loose part looks at a tick.
        struct State
        {
            glm::vec3 position{0.0f}; // Of its middle, in the world
            glm::quat rotation = glm::identity<glm::quat>();
            float flatness = 1.0f; // Its height as a part of the whole one
            float collapse = 0.0f; // Of a soft part, from 0 to 1
        };

        struct Piece
        {
            BreakablePart part;
            bool isLoose = false;
            bool isPressed = false; // A tank has driven over it

            // In the world, only for a loose one of the right kind.
            TumblingPiece motion;
            RollingBarrel barrel;
            glm::vec2 fallDirection{0.0f}; // Of a soft part

            State state;
            State previousState; // One tick earlier
        };

        Breakage breakage;
        std::vector<Piece> pieces;

        // A rectangle around everything that breaks together, in the axes of the model along X and Z. Without a size there is
        // no such part.
        glm::vec2 touchMiddle{0.0f};
        glm::vec2 touchHalfSize{0.0f};
        float reach = 0.0f; // From the origin to the farthest part
    };

    [[nodiscard]] Breakable CreateBreakable(std::span<const BreakablePart> parts, const Breakage& breakage);

    // Whether a tank has touched it. A fence that has lost only a post counts as whole.
    [[nodiscard]] bool IsBroken(const Breakable& thing);

    // One tick. A tank breaks everything that its hull touches: boards fly away, bounce off rocks and walls and stay on the
    // ground, barrels roll, and soft things collapse. The tank does not feel it. Call it after the tanks have moved.
    void BreakThings(entt::registry& registry, const Physics::PhysicsWorld& physics, const World::GroundMap& ground,
                     float seconds, Core::RandomGenerator& random, FlyingDebris& debris);

    // Poses the broken things for the picture. The factor says how much of the time between the last two ticks has passed,
    // see Core::FixedTimestep.
    void PoseBreakables(entt::registry& registry, float interpolationFactor);

    // Everything is whole again.
    void ResetBreakables(entt::registry& registry);
}
