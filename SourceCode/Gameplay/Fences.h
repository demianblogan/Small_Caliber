#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/TumblingPiece.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // A part of a section, in the axes of the model: one for every node, in the same order.
    struct FencePieceShape
    {
        glm::vec3 middle{0.0f};
        glm::vec3 halfSize{0.0f};
        bool isPost = false; // Stands in the ground and holds the boards
    };

    [[nodiscard]] std::vector<FencePieceShape> FindFencePieces(const Renderer::ModelData& model);

    // A component of a section of a fence and of the post that closes a row.
    struct Fence
    {
        struct Piece
        {
            FencePieceShape shape;
            bool isLoose = false;
            bool isPressed = false; // A tank has driven over it
            TumblingPiece motion;   // In the world, only for a loose piece

            // One tick earlier.
            glm::vec3 previousPosition{0.0f};
            glm::quat previousRotation = glm::identity<glm::quat>();
        };

        glm::vec3 splinterColor{1.0f}; // In linear numbers
        std::vector<Piece> pieces;
    };

    // One tick. A tank breaks every section that its hull touches: the boards fly away, bounce off rocks and walls and stay on
    // the ground. A post falls only when the hull itself runs into it, because it may still hold the next section. The tank
    // does not feel it. Call it after the tanks have moved.
    void BreakFences(entt::registry& registry, const Physics::PhysicsWorld& physics, const World::GroundMap& ground,
                     float seconds, Core::RandomGenerator& random, FlyingDebris& debris);

    // Poses the broken sections for the picture. The factor says how much of the time between the last two ticks has passed,
    // see Core::FixedTimestep.
    void PoseFences(entt::registry& registry, float interpolationFactor);

    // All fences are whole again.
    void ResetFences(entt::registry& registry);
}
