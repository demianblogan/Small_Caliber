#include "Gameplay/Breakables.h"

#include "Gameplay/TankHulls.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);

        glm::mat4 CreateTransform(const World::Placement& placement)
        {
            const glm::mat4 turned =
                glm::rotate(glm::translate(glm::mat4(1.0f), placement.position), placement.heading, VerticalAxis);

            return glm::scale(turned, placement.scale);
        }

        glm::vec2 GetGroundPlace(const glm::vec3& position)
        {
            return glm::vec2(position.x, position.z);
        }

        BreakablePart::Kind FindKind(std::string_view name)
        {
            using enum BreakablePart::Kind;
            static constexpr std::array Kinds{
                std::pair{std::string_view("Post"), Separate},     std::pair{std::string_view("Stone"), Separate},
                std::pair{std::string_view("Log"), Separate},      std::pair{std::string_view("Shaft"), Separate},
                std::pair{std::string_view("Mushroom"), Separate}, std::pair{std::string_view("Barrel"), Barrel},
                std::pair{std::string_view("Hay"), Soft},          std::pair{std::string_view("Tent"), Soft},
                std::pair{std::string_view("Net"), Soft},          std::pair{std::string_view("Parachute"), Soft},
                std::pair{std::string_view("Reeds"), Soft},        std::pair{std::string_view("Ash"), Fixed},
            };

            for (const auto& [beginning, kind] : Kinds)
                if (name.starts_with(beginning))
                    return kind;

            return Board;
        }

        // Whether the hull is at the rectangle around the parts that break together.
        bool IsTouchingThing(const Hull& hull, const Breakable& thing, const glm::mat4& transform)
        {
            constexpr float TouchDistance = 0.12f; // In meters
            constexpr int PointCount = 9;          // Along each side; a hull is much larger than the gaps between them

            if (thing.touchHalfSize == glm::vec2(0.0f))
                return false;

            for (int point = 0; point < PointCount * PointCount; ++point)
            {
                const glm::vec2 share = glm::vec2(point % PointCount, point / PointCount) * (2.0f / (PointCount - 1)) - 1.0f;
                const glm::vec2 place = thing.touchMiddle + thing.touchHalfSize * share;
                if (CalculateGap(hull, GetGroundPlace(transform * glm::vec4(place.x, 0.0f, place.y, 1.0f))) < TouchDistance)
                    return true;
            }

            return false;
        }

        bool IsTouchingPart(const Hull& hull, const BreakablePart& part, const glm::mat4& transform)
        {
            constexpr float TouchDistance = 0.10f; // In meters, less than for a fence: its boards fall together with the post
            constexpr int PointCount = 5;

            // A log is long, so its middle is not enough.
            const glm::vec3 size = part.halfSize;
            const glm::vec3 longSide = size.x >= size.y && size.x >= size.z ? glm::vec3(size.x, 0.0f, 0.0f)
                                       : size.y >= size.z                   ? glm::vec3(0.0f, size.y, 0.0f)
                                                                            : glm::vec3(0.0f, 0.0f, size.z);
            for (int point = 0; point < PointCount; ++point)
            {
                const float share = static_cast<float>(point) * 2.0f / (PointCount - 1) - 1.0f;
                const glm::vec4 place = transform * part.transform * glm::vec4(part.middle + longSide * share, 1.0f);
                if (CalculateGap(hull, GetGroundPlace(place)) < TouchDistance)
                    return true;
            }

            return false;
        }

        // Along the way of the tank; for one that turns on the spot, away from it.
        glm::vec2 ChooseWay(const Hull& hull, const glm::vec2& place)
        {
            constexpr float MinSpeed = 1.5f; // In meters per second

            const float speed = glm::length(hull.velocity);

            return speed > MinSpeed ? hull.velocity / speed : ChooseFallDirection(hull, place);
        }

        // The nearer a piece is to the hull, the harder it is hit.
        void Throw(Breakable::Piece& piece, const World::Placement& placement, const Hull& hull, Core::RandomGenerator& random)
        {
            constexpr float Reach = 1.6f;    // In meters
            constexpr float MinSpeed = 1.5f; // In meters per second, when a tank turns on the spot

            const float hullSpeed = glm::length(hull.velocity);
            const glm::vec3 middle = piece.state.position;
            const glm::vec2 way = ChooseWay(hull, GetGroundPlace(middle));
            const glm::vec3 direction(way.x, 0.0f, way.y);
            const glm::vec3 side = glm::cross(VerticalAxis, direction);
            const float speed = std::max(hullSpeed, MinSpeed);
            const float nearness = 1.0f - std::clamp(CalculateGap(hull, GetGroundPlace(middle)) / Reach, 0.0f, 1.0f);

            piece.motion = TumblingPiece{
                .halfSize = piece.part.halfSize * placement.scale,
                .position = middle,
                .rotation = piece.state.rotation,
                .velocity = direction * (speed * glm::mix(0.30f, 0.85f, nearness) * random.Generate(0.8f, 1.2f)) +
                            side * random.Generate(-1.3f, 1.3f) +
                            VerticalAxis * (glm::mix(0.6f, 2.6f, nearness) * random.Generate(0.7f, 1.3f)),
                // The top goes ahead.
                .spin = side * (speed * random.Generate(0.2f, 0.9f)) + VerticalAxis * random.Generate(-2.5f, 2.5f) +
                        direction * random.Generate(-1.8f, 1.8f),
            };
        }

        // One that is hit beside the middle of the hull gets out of the way of the tank.
        void Kick(Breakable::Piece& piece, const World::Placement& placement, const Hull& hull, Core::RandomGenerator& random)
        {
            constexpr float SideShare = 0.7f;
            constexpr float MinSpeed = 1.5f; // In meters per second

            const glm::vec2 place = GetGroundPlace(piece.state.position);
            const float offset = glm::dot(place - hull.middle, hull.right) / hull.halfSize.x;
            const glm::vec2 way = glm::normalize(ChooseWay(hull, place) + hull.right * (offset * SideShare));
            const float speed = std::max(glm::length(hull.velocity), MinSpeed) * random.Generate(1.15f, 1.45f);

            const glm::vec3 halfSize = piece.part.halfSize * placement.scale;
            piece.barrel = RollingBarrel{
                .radius = halfSize.x,
                .halfLength = halfSize.y,
                .position = piece.state.position,
                .velocity = glm::vec3(way.x * speed, random.Generate(1.0f, 1.8f), way.y * speed),
                .rollDirection = glm::vec3(way.x, 0.0f, way.y),
                .startRotation = piece.state.rotation,
            };
        }

        void ThrowSplinters(const Breakage& breakage, const glm::vec3& middle, const Hull& hull, Core::RandomGenerator& random,
                            FlyingDebris& debris)
        {
            for (int splinter = 0; splinter < breakage.splinterCount; ++splinter)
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
                    .color = breakage.splinterColor * random.Generate(0.8f, 1.2f),
                    .seed = random.Generate(0.0f, 1.0f),
                    .restHeight = 0.5f,
                });
        }

        void BounceOffObstacles(const glm::vec3& position, glm::vec3& velocity, const Physics::PhysicsWorld& physics,
                                float seconds)
        {
            constexpr float Distance = 0.35f; // In meters, from the middle of the piece
            constexpr float HopShare = 0.3f;  // Of the speed towards the obstacle

            const glm::vec3 speed(velocity.x, 0.0f, velocity.z);
            const float length = glm::length(speed);
            if (length < 0.01f)
                return;

            const glm::vec3 way = speed / length * (Distance + length * seconds);
            if (const std::optional<glm::vec3> side = physics.FindObstacle(position, position + way))
                velocity -= *side * (std::min(glm::dot(speed, *side), 0.0f) * (1.0f + HopShare));
        }

        float GetMeadowShare(const World::GroundMap& ground, const glm::vec2& place)
        {
            const World::GroundShares shares = ground.Read(place);

            return std::max(1.0f - shares.dirt - shares.sand, 0.0f);
        }

        void MoveBoard(Breakable::Piece& piece, std::span<const Hull> hulls, const Physics::PhysicsWorld& physics,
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

            BounceOffObstacles(piece.motion.position, piece.motion.velocity, physics, seconds);
            Tumble(piece.motion, (piece.isPressed ? PressedHeight : HeightOnMeadow) * GetMeadowShare(ground, place), seconds);
            piece.state.position = piece.motion.position;
            piece.state.rotation = piece.motion.rotation;
        }

        void MoveBarrel(Breakable::Piece& piece, std::span<const Hull> hulls, const Physics::PhysicsWorld& physics,
                        const World::GroundMap& ground, float seconds)
        {
            // A barrel is heavier than a board and presses the grass down; a flat one would not be seen there. In meters.
            constexpr float HeightOnMeadow = 0.12f;
            constexpr float FlatHeightOnMeadow = 0.30f;

            RollingBarrel& barrel = piece.barrel;
            const glm::vec2 place = GetGroundPlace(barrel.position);
            if (!barrel.isCrushed &&
                std::ranges::any_of(hulls, [&](const Hull& hull) { return CalculateGap(hull, place) < 0.0f; }))
            {
                barrel.isCrushed = true;
                barrel.isResting = false;
            }

            if (barrel.isResting)
                return;

            BounceOffObstacles(barrel.position, barrel.velocity, physics, seconds);
            Roll(barrel, (barrel.isCrushed ? FlatHeightOnMeadow : HeightOnMeadow) * GetMeadowShare(ground, place), seconds);
            piece.state.position = barrel.position;
            piece.state.rotation = CalculateRotation(barrel);
            piece.state.flatness = barrel.flatness;
        }

        void MoveLoosePiece(Breakable::Piece& piece, std::span<const Hull> hulls, const Physics::PhysicsWorld& physics,
                            const World::GroundMap& ground, float seconds)
        {
            constexpr float CollapseTime = 0.35f; // In seconds

            piece.previousState = piece.state;
            switch (piece.part.kind)
            {
                case BreakablePart::Kind::Barrel:
                    MoveBarrel(piece, hulls, physics, ground, seconds);
                    break;
                case BreakablePart::Kind::Soft:
                    piece.state.collapse = std::min(piece.state.collapse + seconds / CollapseTime, 1.0f);
                    break;
                default:
                    MoveBoard(piece, hulls, physics, ground, seconds);
                    break;
            }
        }

        void Break(Breakable::Piece& piece, const World::Placement& placement, const Hull& hull, Core::RandomGenerator& random)
        {
            const glm::mat4 transform = CreateTransform(placement);
            piece.isLoose = true;
            piece.state = Breakable::State{
                .position = glm::vec3(transform * piece.part.transform * glm::vec4(piece.part.middle, 1.0f)),
                .rotation = glm::angleAxis(placement.heading, VerticalAxis) * glm::quat_cast(glm::mat3(piece.part.transform)),
            };
            piece.previousState = piece.state;

            switch (piece.part.kind)
            {
                case BreakablePart::Kind::Barrel:
                    Kick(piece, placement, hull, random);
                    break;
                case BreakablePart::Kind::Soft:
                    piece.fallDirection = ChooseWay(hull, GetGroundPlace(piece.state.position));
                    break;
                default:
                    Throw(piece, placement, hull, random);
                    break;
            }
        }

        // From the axes of the node to the world, for a part that flies, rolls or lies.
        glm::mat4 PoseLoosePiece(const Breakable::Piece& piece, const glm::vec3& scale, float interpolationFactor)
        {
            constexpr float Dent = 0.86f; // A barrel is not quite round any more

            const Breakable::State& previous = piece.previousState;
            const glm::vec3 position = glm::mix(previous.position, piece.state.position, interpolationFactor);
            const glm::quat rotation = glm::slerp(previous.rotation, piece.state.rotation, interpolationFactor);
            const float flatness = glm::mix(previous.flatness, piece.state.flatness, interpolationFactor);
            const glm::vec3 dents(1.0f, 1.0f, piece.part.kind == BreakablePart::Kind::Barrel ? Dent : 1.0f);

            const glm::mat4 flat = glm::scale(glm::translate(glm::mat4(1.0f), position), glm::vec3(1.0f, flatness, 1.0f));

            return glm::scale(flat * glm::mat4_cast(rotation), scale * dents) *
                   glm::translate(glm::mat4(1.0f), -piece.part.middle);
        }

        // The same for a soft part, which stays on its place: it becomes lower and wider, and its top falls away from the
        // tank.
        glm::mat4 PoseSoftPiece(const Breakable::Piece& piece, const glm::mat4& transform, float flatShare,
                                float interpolationFactor)
        {
            constexpr float LeanShare = 0.45f;
            constexpr float WidthGrowth = 0.22f;

            const float collapse = glm::mix(piece.previousState.collapse, piece.state.collapse, interpolationFactor);
            const float fallen = collapse * collapse; // Slow at first
            const float height = glm::mix(1.0f, flatShare, fallen);
            const float width = 1.0f + WidthGrowth * fallen;
            const glm::vec2 lean = piece.fallDirection * (LeanShare * collapse);

            // Around the point on the ground below its middle. Reeds may stand in the bed of a brook.
            const glm::vec3 pivot(piece.state.position.x, transform[3].y, piece.state.position.z);
            glm::mat4 press(1.0f);
            press[0] = glm::vec4(width, 0.0f, 0.0f, 0.0f);
            press[1] = glm::vec4(lean.x, height, lean.y, 0.0f);
            press[2] = glm::vec4(0.0f, 0.0f, width, 0.0f);

            return glm::translate(glm::mat4(1.0f), pivot) * press * glm::translate(glm::mat4(1.0f), -pivot) * transform *
                   piece.part.transform;
        }
    }

    std::vector<BreakablePart> FindBreakableParts(const Renderer::ModelData& model)
    {
        std::vector<BreakablePart> parts;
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

            parts.push_back(BreakablePart{
                .kind = FindKind(node.name),
                .transform = node.transform,
                .middle = (lowest + highest) * 0.5f,
                .halfSize = (highest - lowest) * 0.5f,
            });
        }

        return parts;
    }

    Breakable CreateBreakable(std::span<const BreakablePart> parts, const Breakage& breakage)
    {
        constexpr float SoftShare = 0.75f; // The edge of a roll of hay or of a tent with its ropes gives way

        Breakable thing{.breakage = breakage};
        glm::vec2 lowest(std::numeric_limits<float>::max());
        glm::vec2 highest(std::numeric_limits<float>::lowest());
        for (const BreakablePart& part : parts)
        {
            thing.pieces.push_back(Breakable::Piece{.part = part});

            // The box around the turned box.
            const glm::mat3 axes(part.transform);
            const glm::vec2 middle = GetGroundPlace(part.transform * glm::vec4(part.middle, 1.0f));
            glm::vec2 halfSize = GetGroundPlace(glm::abs(axes[0]) * part.halfSize.x + glm::abs(axes[1]) * part.halfSize.y +
                                                glm::abs(axes[2]) * part.halfSize.z);
            thing.reach = std::max(thing.reach, glm::length(middle) + glm::length(halfSize));
            if (part.kind == BreakablePart::Kind::Separate || part.kind == BreakablePart::Kind::Fixed)
                continue;

            if (part.kind == BreakablePart::Kind::Soft)
                halfSize *= SoftShare;
            lowest = glm::min(lowest, middle - halfSize);
            highest = glm::max(highest, middle + halfSize);
        }

        if (lowest.x < highest.x)
        {
            thing.touchMiddle = (lowest + highest) * 0.5f;
            thing.touchHalfSize = (highest - lowest) * 0.5f;
        }

        return thing;
    }

    bool IsBroken(const Breakable& thing)
    {
        return std::ranges::any_of(thing.pieces, [](const Breakable::Piece& piece)
                                   { return piece.isLoose && piece.part.kind != BreakablePart::Kind::Separate; });
    }

    void BreakThings(entt::registry& registry, const Physics::PhysicsWorld& physics, const World::GroundMap& ground,
                     float seconds, Core::RandomGenerator& random, FlyingDebris& debris)
    {
        const std::vector<Hull> hulls = CollectHulls(registry);
        for (const auto [entity, thing, placement] : registry.view<Breakable, const World::Placement>().each())
        {
            for (Breakable::Piece& piece : thing.pieces)
                if (piece.isLoose)
                    MoveLoosePiece(piece, hulls, physics, ground, seconds);

            const glm::mat4 transform = CreateTransform(placement);
            for (const Hull& hull : hulls)
            {
                // Most tanks are far away from most things.
                constexpr float Margin = 0.2f; // In meters
                const float reach = glm::length(hull.halfSize) + thing.reach * placement.scale.x + Margin;
                if (glm::distance(hull.middle, GetGroundPlace(placement.position)) > reach)
                    continue;

                const bool isTouchingThing = IsTouchingThing(hull, thing, transform);
                for (Breakable::Piece& piece : thing.pieces)
                {
                    if (piece.isLoose || piece.part.kind == BreakablePart::Kind::Fixed)
                        continue;

                    const bool isSeparate = piece.part.kind == BreakablePart::Kind::Separate;
                    if (!(isSeparate ? IsTouchingPart(hull, piece.part, transform) : isTouchingThing))
                        continue;

                    Break(piece, placement, hull, random);
                    ThrowSplinters(thing.breakage, piece.state.position, hull, random, debris);
                    registry.emplace_or_replace<World::Pose>(entity);
                }
            }
        }
    }

    void PoseBreakables(entt::registry& registry, float interpolationFactor)
    {
        for (const auto [entity, thing, placement, pose] :
             registry.view<const Breakable, const World::Placement, World::Pose>().each())
        {
            const glm::mat4 transform = CreateTransform(placement);
            const glm::mat4 toModel = glm::inverse(transform);
            pose.nodeTransforms.clear();

            // Reeds that lie on the ground feel no wind.
            if (World::Appearance* appearance = registry.try_get<World::Appearance>(entity); appearance != nullptr)
                appearance->windShare = 1.0f - thing.pieces.front().state.collapse;

            for (const Breakable::Piece& piece : thing.pieces)
                if (!piece.isLoose)
                    pose.nodeTransforms.push_back(piece.part.transform);
                else if (piece.part.kind == BreakablePart::Kind::Soft)
                    pose.nodeTransforms.push_back(
                        toModel * PoseSoftPiece(piece, transform, thing.breakage.flatShare, interpolationFactor));
                else
                    pose.nodeTransforms.push_back(toModel * PoseLoosePiece(piece, placement.scale, interpolationFactor));
        }
    }

    void ResetBreakables(entt::registry& registry)
    {
        for (const auto [entity, thing] : registry.view<Breakable>().each())
        {
            for (Breakable::Piece& piece : thing.pieces)
                piece = Breakable::Piece{.part = piece.part};
            registry.remove<World::Pose>(entity);
            if (World::Appearance* appearance = registry.try_get<World::Appearance>(entity); appearance != nullptr)
                appearance->windShare = 1.0f;
        }
    }
}
