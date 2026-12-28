#include "Gameplay/Fences.h"

#include "Gameplay/Props.h"
#include "Gameplay/TankHulls.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cassert>
#include <limits>
#include <numbers>
#include <optional>
#include <span>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);

        glm::mat4 CreateTransform(const World::Placement& placement)
        {
            return glm::rotate(glm::translate(glm::mat4(1.0f), placement.position), placement.heading, VerticalAxis);
        }

        glm::vec2 GetGroundPlace(const glm::vec3& position)
        {
            return glm::vec2(position.x, position.z);
        }

        // Between the hull and the boards, which reach from post to post.
        bool IsTouchingBoards(const Hull& hull, const glm::mat4& transform)
        {
            constexpr float TouchDistance = 0.12f; // In meters
            constexpr int PointCount = 9;

            for (int point = 0; point < PointCount; ++point)
            {
                const float x = (static_cast<float>(point) / (PointCount - 1) - 0.5f) * FenceSectionLength;
                if (CalculateGap(hull, GetGroundPlace(transform * glm::vec4(x, 0.0f, 0.0f, 1.0f))) < TouchDistance)
                    return true;
            }

            return false;
        }

        bool IsTouchingPost(const Hull& hull, const glm::vec3& post)
        {
            constexpr float TouchDistance = 0.10f; // In meters, less than for the boards: they fall together with the post

            return CalculateGap(hull, GetGroundPlace(post)) < TouchDistance;
        }

        // The nearer a piece is to the hull, the harder it is hit.
        void Loosen(Fence::Piece& piece, const World::Placement& placement, const glm::vec3& middle, const Hull& hull,
                    Core::RandomGenerator& random)
        {
            constexpr float Reach = 1.6f;    // In meters
            constexpr float MinSpeed = 1.5f; // In meters per second, when a tank turns on the spot

            const float hullSpeed = glm::length(hull.velocity);
            const glm::vec2 way =
                hullSpeed > MinSpeed ? hull.velocity / hullSpeed : ChooseFallDirection(hull, GetGroundPlace(middle));
            const glm::vec3 direction(way.x, 0.0f, way.y);
            const glm::vec3 side = glm::cross(VerticalAxis, direction);
            const float speed = std::max(hullSpeed, MinSpeed);
            const float nearness = 1.0f - std::clamp(CalculateGap(hull, GetGroundPlace(middle)) / Reach, 0.0f, 1.0f);

            piece.isLoose = true;
            piece.motion = TumblingPiece{
                .halfSize = piece.shape.halfSize,
                .position = middle,
                .rotation = glm::angleAxis(placement.heading, VerticalAxis),
                .velocity = direction * (speed * glm::mix(0.30f, 0.85f, nearness) * random.Generate(0.8f, 1.2f)) +
                            side * random.Generate(-1.3f, 1.3f) +
                            VerticalAxis * (glm::mix(0.6f, 2.6f, nearness) * random.Generate(0.7f, 1.3f)),
                // The top goes ahead.
                .spin = side * (speed * random.Generate(0.2f, 0.9f)) + VerticalAxis * random.Generate(-2.5f, 2.5f) +
                        direction * random.Generate(-1.8f, 1.8f),
            };
            piece.previousPosition = piece.motion.position;
            piece.previousRotation = piece.motion.rotation;
        }

        void ThrowSplinters(const Fence& fence, const glm::vec3& middle, const Hull& hull, Core::RandomGenerator& random,
                            FlyingDebris& debris)
        {
            constexpr int Count = 4;

            for (int splinter = 0; splinter < Count; ++splinter)
                debris.Add(FlyingPiece{
                    .kind = Renderer::DebrisPiece::Kind::GrassShred, // Long and thin
                    .position = middle + glm::vec3(random.Generate(-0.4f, 0.4f), random.Generate(-0.1f, 0.3f),
                                                   random.Generate(-0.4f, 0.4f)),
                    .velocity = glm::vec3(hull.velocity.x + random.Generate(-2.0f, 2.0f), random.Generate(1.5f, 4.0f),
                                          hull.velocity.y + random.Generate(-2.0f, 2.0f)),
                    .radius = random.Generate(0.07f, 0.15f),
                    .lifeTime = random.Generate(2.0f, 4.0f),
                    .turn = random.Generate(0.0f, 2.0f * std::numbers::pi_v<float>),
                    .turnSpeed = random.Generate(-9.0f, 9.0f),
                    .color = fence.splinterColor * random.Generate(0.8f, 1.2f),
                    .seed = random.Generate(0.0f, 1.0f),
                    .restHeight = 0.5f,
                });
        }

        void BounceOffObstacles(TumblingPiece& piece, const Physics::PhysicsWorld& physics, float seconds)
        {
            constexpr float Distance = 0.35f; // In meters, from the middle of the piece
            constexpr float HopShare = 0.3f;  // Of the speed towards the obstacle

            const glm::vec3 speed(piece.velocity.x, 0.0f, piece.velocity.z);
            const float length = glm::length(speed);
            if (length < 0.01f)
                return;

            const glm::vec3 way = speed / length * (Distance + length * seconds);
            if (const std::optional<glm::vec3> side = physics.FindObstacle(piece.position, piece.position + way))
                piece.velocity -= *side * (std::min(glm::dot(speed, *side), 0.0f) * (1.0f + HopShare));
        }

        void MoveLoosePiece(Fence::Piece& piece, std::span<const Hull> hulls, const Physics::PhysicsWorld& physics,
                            const World::GroundMap& ground, float seconds)
        {
            // The blades carry a board, or nobody would see it on a meadow. In meters.
            constexpr float HeightOnMeadow = 0.40f;
            constexpr float PressedHeight = 0.28f;

            const glm::vec2 place = GetGroundPlace(piece.motion.position);
            if (!piece.isPressed &&
                std::ranges::any_of(hulls, [&](const Hull& hull) { return CalculateGap(hull, place) < 0.0f; }))
            {
                piece.isPressed = true;
                piece.motion.isResting = false;
                piece.motion.calmTime = 0.0f;
            }

            if (piece.motion.isResting)
                return;

            const World::GroundShares shares = ground.Read(place);
            const float meadow = std::max(1.0f - shares.dirt - shares.sand, 0.0f);
            BounceOffObstacles(piece.motion, physics, seconds);
            Tumble(piece.motion, (piece.isPressed ? PressedHeight : HeightOnMeadow) * meadow, seconds);
        }
    }

    std::vector<FencePieceShape> FindFencePieces(const Renderer::ModelData& model)
    {
        std::vector<FencePieceShape> pieces;
        for (const Renderer::ModelNode& node : model.nodes)
        {
            assert(node.mesh.has_value() && !node.parent.has_value());

            glm::vec3 lowest(std::numeric_limits<float>::max());
            glm::vec3 highest(std::numeric_limits<float>::lowest());
            for (const Renderer::Vertex& vertex : model.meshes[*node.mesh].vertices)
            {
                lowest = glm::min(lowest, vertex.position);
                highest = glm::max(highest, vertex.position);
            }

            pieces.push_back(FencePieceShape{
                .middle = (lowest + highest) * 0.5f, .halfSize = (highest - lowest) * 0.5f, .isPost = node.name == "Post"});
        }

        return pieces;
    }

    void BreakFences(entt::registry& registry, const Physics::PhysicsWorld& physics, const World::GroundMap& ground,
                     float seconds, Core::RandomGenerator& random, FlyingDebris& debris)
    {
        const std::vector<Hull> hulls = CollectHulls(registry);
        for (const auto [entity, fence, placement] : registry.view<Fence, const World::Placement>().each())
        {
            const glm::mat4 transform = CreateTransform(placement);
            for (Fence::Piece& piece : fence.pieces)
                if (piece.isLoose)
                {
                    piece.previousPosition = piece.motion.position;
                    piece.previousRotation = piece.motion.rotation;
                    MoveLoosePiece(piece, hulls, physics, ground, seconds);
                }

            for (const Hull& hull : hulls)
            {
                // Most tanks are far away from most fences.
                const float reach = glm::length(hull.halfSize) + FenceSectionLength;
                if (glm::distance(hull.middle, GetGroundPlace(placement.position)) > reach)
                    continue;

                const bool isTouchingBoards = IsTouchingBoards(hull, transform);
                for (Fence::Piece& piece : fence.pieces)
                {
                    const glm::vec3 middle(transform * glm::vec4(piece.shape.middle, 1.0f));
                    if (piece.isLoose || !(piece.shape.isPost ? IsTouchingPost(hull, middle) : isTouchingBoards))
                        continue;

                    Loosen(piece, placement, middle, hull, random);
                    ThrowSplinters(fence, middle, hull, random, debris);
                    registry.emplace_or_replace<World::Pose>(entity);
                }
            }
        }
    }

    void PoseFences(entt::registry& registry, float interpolationFactor)
    {
        for (const auto [entity, fence, placement, pose] :
             registry.view<const Fence, const World::Placement, World::Pose>().each())
        {
            const glm::mat4 toModel = glm::inverse(CreateTransform(placement));
            pose.nodeTransforms.clear();
            for (const Fence::Piece& piece : fence.pieces)
            {
                if (!piece.isLoose)
                {
                    pose.nodeTransforms.emplace_back(1.0f);
                    continue;
                }

                const glm::vec3 position = glm::mix(piece.previousPosition, piece.motion.position, interpolationFactor);
                const glm::quat rotation = glm::slerp(piece.previousRotation, piece.motion.rotation, interpolationFactor);
                pose.nodeTransforms.push_back(toModel * glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation) *
                                              glm::translate(glm::mat4(1.0f), -piece.shape.middle));
            }
        }
    }

    void ResetFences(entt::registry& registry)
    {
        for (const auto [entity, fence] : registry.view<Fence>().each())
        {
            for (Fence::Piece& piece : fence.pieces)
                piece = Fence::Piece{.shape = piece.shape};
            registry.remove<World::Pose>(entity);
        }
    }
}
