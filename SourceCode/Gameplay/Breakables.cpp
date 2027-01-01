#include "Gameplay/Breakables.h"

#include "Gameplay/Solid.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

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
        constexpr float PieceRadius = 0.35f; // Of boards and barrels, when they bounce off a wall. In meters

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
                std::pair{std::string_view("Bale"), Bale},         std::pair{std::string_view("Hay"), Soft},
                std::pair{std::string_view("Tent"), Soft},         std::pair{std::string_view("Net"), Soft},
                std::pair{std::string_view("Parachute"), Soft},    std::pair{std::string_view("Reeds"), Soft},
                std::pair{std::string_view("Ash"), Fixed},         std::pair{std::string_view("Heap"), Heap},
                std::pair{std::string_view("Sawdust"), Fixed},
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

        // What throws a part away: a hull or an explosion.
        struct Blow
        {
            glm::vec2 direction{0.0f, -1.0f};     // Along X and Z, with the length 1
            glm::vec2 kickDirection{0.0f, -1.0f}; // The same for things that roll: they get out of the way of a hull
            float speed = 0.0f;                   // In meters per second
            float liftSpeed = 0.0f;               // The same upwards
            float nearness = 1.0f;                // The nearer it is, the harder the part is hit. From 0 to 1
        };

        // Along the way of the tank; for one that turns on the spot, away from it.
        glm::vec2 ChooseWay(const Hull& hull, const glm::vec2& place)
        {
            constexpr float MinSpeed = 1.5f; // In meters per second

            const float speed = glm::length(hull.velocity);

            return speed > MinSpeed ? hull.velocity / speed : ChooseFallDirection(hull, place);
        }

        Blow CalculateBlow(const Hull& hull, const glm::vec2& place)
        {
            constexpr float Reach = 1.6f;    // In meters
            constexpr float MinSpeed = 1.5f; // In meters per second, when a tank turns on the spot
            constexpr float KickSideShare = 0.7f;

            const glm::vec2 way = ChooseWay(hull, place);
            const float offset = glm::dot(place - hull.middle, hull.right) / hull.halfSize.x;

            return Blow{
                .direction = way,
                .kickDirection = glm::normalize(way + hull.right * (offset * KickSideShare)),
                .speed = std::max(glm::length(hull.velocity), MinSpeed),
                .liftSpeed = 2.6f,
                .nearness = 1.0f - std::clamp(CalculateGap(hull, place) / Reach, 0.0f, 1.0f),
            };
        }

        Blow CalculateBlow(const ShellHit& hit, const glm::vec2& place)
        {
            constexpr float Reach = 2.6f; // In meters

            // As if the shell had exploded a little earlier: what is right in front of it flies on in its direction.
            constexpr float ShellShare = 0.7f; // In meters

            const glm::vec2 explosion = GetGroundPlace(hit.position);
            const glm::vec2 shellDirection = GetGroundPlace(hit.direction);
            const glm::vec2 way = place - explosion + shellDirection * ShellShare;
            const float length = glm::length(way);
            const glm::vec2 direction = length > 0.01f ? way / length : shellDirection;

            return Blow{
                .direction = direction,
                .kickDirection = direction,
                .speed = 6.5f,
                .liftSpeed = 5.5f,
                .nearness = 1.0f - std::clamp(glm::distance(place, explosion) / Reach, 0.0f, 1.0f),
            };
        }

        void Throw(Breakable::Piece& piece, const World::Placement& placement, const Blow& blow, Core::RandomGenerator& random)
        {
            constexpr float HeavyShare = 0.5f; // For every cubic meter: a log hardly flies

            const glm::vec3 halfSize = piece.part.halfSize * placement.scale;
            const glm::vec3 direction(blow.direction.x, 0.0f, blow.direction.y);
            const glm::vec3 side = glm::cross(VerticalAxis, direction);
            const float lightness = 1.0f / (1.0f + HeavyShare * 8.0f * halfSize.x * halfSize.y * halfSize.z);
            const float speed = blow.speed * lightness;

            piece.motion = TumblingPiece{
                .halfSize = halfSize,
                .position = piece.state.position,
                .rotation = piece.state.rotation,
                .velocity =
                    direction * (speed * glm::mix(0.30f, 0.85f, blow.nearness) * random.Generate(0.8f, 1.2f)) +
                    side * (lightness * random.Generate(-1.3f, 1.3f)) +
                    VerticalAxis * (lightness * glm::mix(0.6f, blow.liftSpeed, blow.nearness) * random.Generate(0.7f, 1.3f)),
                // The top goes ahead.
                .spin = lightness * (side * (blow.speed * random.Generate(0.2f, 0.9f)) +
                                     VerticalAxis * random.Generate(-2.5f, 2.5f) + direction * random.Generate(-1.8f, 1.8f)),
            };
        }

        void Kick(Breakable::Piece& piece, const World::Placement& placement, const Blow& blow, Core::RandomGenerator& random)
        {
            const float speed = blow.speed * random.Generate(1.15f, 1.45f);

            const glm::vec3 halfSize = piece.part.halfSize * placement.scale;
            piece.barrel = RollingBarrel{
                .radius = halfSize.x,
                .halfLength = halfSize.y,
                .position = piece.state.position,
                .velocity = glm::vec3(blow.kickDirection.x * speed, random.Generate(1.0f, 1.8f), blow.kickDirection.y * speed),
                .rollDirection = glm::vec3(blow.kickDirection.x, 0.0f, blow.kickDirection.y),
                .startRotation = piece.state.rotation,
            };
        }

        void ThrowSplinters(const glm::vec3& color, int count, const glm::vec3& middle, const glm::vec2& velocity,
                            Core::RandomGenerator& random, FlyingDebris& debris)
        {
            for (int splinter = 0; splinter < count; ++splinter)
                debris.Add(FlyingPiece{
                    .kind = Renderer::DebrisPiece::Kind::GrassShred, // Long and thin
                    .position = middle + glm::vec3(random.Generate(-0.4f, 0.4f), random.Generate(-0.1f, 0.3f),
                                                   random.Generate(-0.4f, 0.4f)),
                    .velocity = glm::vec3(velocity.x + random.Generate(-2.0f, 2.0f), random.Generate(1.5f, 4.0f),
                                          velocity.y + random.Generate(-2.0f, 2.0f)),
                    .radius = random.Generate(0.07f, 0.15f),
                    .lifeTime = random.Generate(2.0f, 4.0f),
                    .turn = random.Generate(0.0f, 2.0f * std::numbers::pi_v<float>),
                    .turnSpeed = random.Generate(-9.0f, 9.0f),
                    .color = color * random.Generate(0.8f, 1.2f),
                    .seed = random.Generate(0.0f, 1.0f),
                    .restHeight = 0.5f,
                });
        }

        // The distance is that from the middle of the piece to its side, in meters.
        void BounceOffObstacles(const glm::vec3& position, glm::vec3& velocity, const Physics::PhysicsWorld& physics,
                                float distance, float seconds)
        {
            constexpr float HopShare = 0.3f; // Of the speed towards the obstacle

            const glm::vec3 speed(velocity.x, 0.0f, velocity.z);
            const float length = glm::length(speed);
            if (length < 0.01f)
                return;

            const glm::vec3 way = speed / length * (distance + length * seconds);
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

            // A thick sack or a log is seen anyway.
            const glm::vec3& size = piece.motion.halfSize;
            const float thickness = 1.2f * std::min({size.x, size.y, size.z});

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

            BounceOffObstacles(piece.motion.position, piece.motion.velocity, physics, PieceRadius, seconds);
            const float height = std::max((piece.isPressed ? PressedHeight : HeightOnMeadow) - thickness, 0.0f);
            Tumble(piece.motion, height * GetMeadowShare(ground, place), seconds);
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

            BounceOffObstacles(barrel.position, barrel.velocity, physics, PieceRadius, seconds);
            Roll(barrel, (barrel.isCrushed ? FlatHeightOnMeadow : HeightOnMeadow) * GetMeadowShare(ground, place), seconds);
            piece.state.position = barrel.position;
            piece.state.rotation = CalculateRotation(barrel);
            piece.state.flatness = barrel.flatness;
        }

        // The hulls push it in front of them.
        void MoveBale(Breakable::Piece& piece, const Breakage& breakage, std::span<const Hull> hulls,
                      const Physics::PhysicsWorld& physics, const World::GroundMap& ground, float seconds,
                      Core::RandomGenerator& random, FlyingDebris& debris)
        {
            constexpr float HeightOnMeadow = 0.10f; // In meters
            constexpr float SpeedShare = 1.12f;     // Of the hull: it jumps a little ahead
            constexpr float MinSpeed = 0.5f;        // In meters per second
            constexpr float StrawPerMeter = 1.6f;

            RollingBale& bale = piece.bale;
            for (const Hull& hull : hulls)
            {
                const glm::vec2 place = GetGroundPlace(bale.position);
                const float gap = CalculateGap(hull, place) - bale.radius;
                if (gap >= 0.0f || bale.isTorn)
                    continue;

                const glm::vec2 direction = ChooseFallDirection(hull, place);
                const float hullSpeed = glm::dot(hull.velocity, direction);
                Push(bale, direction, std::max(hullSpeed * SpeedShare, MinSpeed));

                // Out of the hull, but not into a wall. One that has no way out is torn.
                const glm::vec3 way(direction.x, 0.0f, direction.y);
                if (!physics.FindObstacle(bale.position, bale.position + way * (bale.radius - gap)).has_value())
                    bale.position -= way * gap;
                else if (CalculateGap(hull, place) < 0.0f)
                    bale.isTorn = true;
            }
            if (bale.isResting)
                return;

            glm::vec3 velocity(bale.velocity.x, 0.0f, bale.velocity.y);
            for (const float end : {-1.0f, 0.0f, 1.0f}) // It is long, so its middle is not enough
                BounceOffObstacles(bale.position + bale.axis * (end * bale.halfLength), velocity, physics, bale.radius,
                                   seconds);
            bale.velocity = GetGroundPlace(velocity);
            if (!bale.isTorn && random.Generate(0.0f, 1.0f) < glm::length(bale.velocity) * StrawPerMeter * seconds)
                ThrowSplinters(breakage.splinterColor, 1, bale.position, bale.velocity, random, debris);

            const glm::vec2 place = GetGroundPlace(bale.position);
            Roll(bale, ground.ReadHeight(place) + HeightOnMeadow * GetMeadowShare(ground, place), seconds);
            piece.state = Breakable::State{.position = bale.position,
                                           .rotation = bale.rotation,
                                           .flatness = CalculateFlatness(bale),
                                           .collapse = bale.tearing};
        }

        void MoveLoosePiece(Breakable::Piece& piece, const Breakage& breakage, std::span<const Hull> hulls,
                            const Physics::PhysicsWorld& physics, const World::GroundMap& ground, float seconds,
                            Core::RandomGenerator& random, FlyingDebris& debris)
        {
            constexpr float CollapseTime = 0.35f; // In seconds

            piece.previousState = piece.state;
            switch (piece.part.kind)
            {
                case BreakablePart::Kind::Barrel:
                    MoveBarrel(piece, hulls, physics, ground, seconds);
                    break;
                case BreakablePart::Kind::Bale:
                    MoveBale(piece, breakage, hulls, physics, ground, seconds, random, debris);
                    break;
                case BreakablePart::Kind::Soft:
                    piece.state.collapse = std::min(piece.state.collapse + seconds / CollapseTime, 1.0f);
                    break;
                default:
                    MoveBoard(piece, hulls, physics, ground, seconds);
                    break;
            }
        }

        glm::vec3 FindMiddle(const BreakablePart& part, const glm::mat4& transform)
        {
            return glm::vec3(transform * part.transform * glm::vec4(part.middle, 1.0f));
        }

        void Break(Breakable::Piece& piece, const World::Placement& placement, const Blow& blow, Core::RandomGenerator& random)
        {
            constexpr float BaleRadiusShare = 0.93f; // The stalks stick out

            piece.isLoose = true;
            piece.state = Breakable::State{
                .position = FindMiddle(piece.part, CreateTransform(placement)),
                .rotation = glm::angleAxis(placement.heading, VerticalAxis) * glm::quat_cast(glm::mat3(piece.part.transform)),
            };
            piece.previousState = piece.state;

            switch (piece.part.kind)
            {
                case BreakablePart::Kind::Barrel:
                    Kick(piece, placement, blow, random);
                    break;
                case BreakablePart::Kind::Soft:
                    piece.fallDirection = blow.direction;
                    break;
                case BreakablePart::Kind::Bale:
                    piece.bale = RollingBale{
                        .radius = piece.part.halfSize.y * placement.scale.y * BaleRadiusShare,
                        .halfLength = piece.part.halfSize.x * placement.scale.x,
                        .position = piece.state.position,
                        .axis = piece.state.rotation * glm::vec3(1.0f, 0.0f, 0.0f),
                        .rotation = piece.state.rotation,
                    };
                    break;
                default:
                    Throw(piece, placement, blow, random);
                    break;
            }
        }

        // From the axes of the node to the world, for a part that flies, rolls or lies.
        glm::mat4 PoseLoosePiece(const Breakable::Piece& piece, const glm::vec3& scale, float interpolationFactor)
        {
            constexpr float Dent = 0.86f;       // A barrel is not quite round any more
            constexpr float TornGrowth = 0.15f; // A torn bale lies on more ground

            const Breakable::State& previous = piece.previousState;
            const glm::vec3 position = glm::mix(previous.position, piece.state.position, interpolationFactor);
            const glm::quat rotation = glm::slerp(previous.rotation, piece.state.rotation, interpolationFactor);
            const float flatness = glm::mix(previous.flatness, piece.state.flatness, interpolationFactor);
            const glm::vec3 dents(1.0f, 1.0f, piece.part.kind == BreakablePart::Kind::Barrel ? Dent : 1.0f);

            const float width = 1.0f + TornGrowth * glm::mix(previous.collapse, piece.state.collapse, interpolationFactor);

            const glm::mat4 flat = glm::scale(glm::translate(glm::mat4(1.0f), position), glm::vec3(width, flatness, width));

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

        // From the rectangle around the parts that break together, in meters.
        float CalculateDistance(const Breakable& thing, const World::Placement& placement, const glm::vec2& place)
        {
            const std::optional<Physics::Box> target = FindTarget(thing, placement);
            if (!target.has_value())
                return std::numeric_limits<float>::max();

            const glm::vec2 way = place - GetGroundPlace(target->position);
            const glm::vec2 right(std::cos(target->heading), -std::sin(target->heading));
            const glm::vec2 turned(glm::dot(way, right), glm::dot(way, glm::vec2(-right.y, right.x)));

            return glm::length(glm::max(glm::abs(turned) - target->size * 0.5f, glm::vec2(0.0f)));
        }

        // The highest part near the place, or nothing.
        Breakable::Piece* FindTop(Breakable& thing, const glm::mat4& transform, const glm::vec2& place)
        {
            Breakable::Piece* top = nullptr;
            float best = std::numeric_limits<float>::lowest();
            for (Breakable::Piece& piece : thing.pieces)
            {
                const glm::vec3 middle = FindMiddle(piece.part, transform);
                const float value = middle.y - glm::distance(GetGroundPlace(middle), place);
                if (!piece.isLoose && value > best)
                {
                    best = value;
                    top = &piece;
                }
            }

            return top;
        }

        // Shells and tanks do not meet a broken thing any more.
        void RemoveObstacles(const entt::registry& registry, entt::entity entity, Physics::PhysicsWorld& physics, bool areGone)
        {
            if (const Solid* solid = registry.try_get<const Solid>(entity); solid != nullptr)
                for (const Physics::BodyHandle body : solid->bodies)
                    physics.SetObstacleActive(body, !areGone);
        }

        Breakable::Piece* FindBale(Breakable& thing)
        {
            const bool isBale = !thing.pieces.empty() && thing.pieces.front().part.kind == BreakablePart::Kind::Bale;

            return isBale ? &thing.pieces.front() : nullptr;
        }

        // Inside the bale while that is whole, and then on the ground below it.
        void MoveHeap(Breakable& thing, const World::GroundMap& ground)
        {
            const Breakable::Piece* bale = FindBale(thing);
            if (bale == nullptr || !bale->isLoose)
                return;

            const float height = ground.ReadHeight(GetGroundPlace(bale->state.position));
            for (Breakable::Piece& piece : thing.pieces)
            {
                if (piece.part.kind != BreakablePart::Kind::Heap)
                    continue;

                Breakable::State state = bale->state;
                state.position.y = glm::mix(state.position.y, height, state.collapse);
                piece.previousState = piece.isLoose ? piece.state : state;
                piece.state = state;
                piece.isLoose = true;
            }
        }

        Hull CreateHull(entt::entity entity, const RollingBale& bale)
        {
            const float speed = glm::length(bale.velocity);
            const glm::vec2 right = GetGroundPlace(bale.axis);
            const glm::vec2 backwards(-right.y, right.x);

            return Hull{
                .tank = entity,
                .middle = GetGroundPlace(bale.position),
                .right = right,
                .backwards = backwards,
                .halfSize = glm::vec2(bale.halfLength, bale.radius),
                .driveDirection = speed > 0.0f ? bale.velocity / speed : -backwards,
                .velocity = bale.velocity,
            };
        }

        // Two bales do not get into each other: the faster one gives its speed to the other one.
        void PushBales(entt::registry& registry, const Physics::PhysicsWorld& physics)
        {
            constexpr float SpeedShare = 0.6f;   // Of the speed towards each other. With 0.5 they would stay together
            constexpr float TearingShare = 0.6f; // Of the radius: so deep only a tank squeezes them, against a wall

            std::vector<RollingBale*> bales;
            for (const auto [entity, thing] : registry.view<Breakable>().each())
                if (Breakable::Piece* piece = FindBale(thing); piece != nullptr && piece->isLoose && !piece->bale.isTorn)
                    bales.push_back(&piece->bale);

            // The direction has the length 1.
            const auto move = [&](RollingBale& bale, const glm::vec2& direction, float distance)
            {
                const glm::vec3 way(direction.x, 0.0f, direction.y);
                if (!physics.FindObstacle(bale.position, bale.position + way * (distance + bale.radius)).has_value())
                    bale.position += way * distance;
                bale.isResting = false;
            };

            for (std::size_t first = 0; first < bales.size(); ++first)
                for (std::size_t second = first + 1; second < bales.size(); ++second)
                {
                    RollingBale& bale = *bales[first];
                    RollingBale& other = *bales[second];
                    const Hull hull = CreateHull(entt::null, bale);
                    const glm::vec2 place = GetGroundPlace(other.position);
                    const float gap = CalculateGap(hull, place) - other.radius;
                    if (gap > -0.001f)
                        continue;

                    const glm::vec2 direction = ChooseFallDirection(hull, place);
                    const float approach = std::max(glm::dot(bale.velocity - other.velocity, direction), 0.0f);
                    bale.velocity -= direction * (approach * SpeedShare);
                    other.velocity += direction * (approach * SpeedShare);
                    move(bale, -direction, gap * -0.5f);
                    move(other, direction, gap * -0.5f);
                    other.isTorn = gap < -other.radius * TearingShare;
                }
        }

        // A thing stops a slow bale. A fast one breaks it and loses a part of its speed. A tank breaks everything.
        bool CanBreak(entt::registry& registry, const Hull& breaker, bool isSeparate)
        {
            constexpr float MinSpeed = 0.4f; // In meters per second, less than that of a bale that a tank pushes
            constexpr float LeftShare = 0.7f;
            constexpr float LeftSharePost = 0.9f;

            Breakable* const thing = registry.try_get<Breakable>(breaker.tank);
            if (thing == nullptr)
                return true;

            RollingBale& bale = FindBale(*thing)->bale;
            if (glm::length(bale.velocity) < MinSpeed)
            {
                bale.velocity = glm::vec2(0.0f);
                return false;
            }
            bale.velocity *= isSeparate ? LeftSharePost : LeftShare;

            return true;
        }

        void MoveTarget(const entt::registry& registry, entt::entity entity, Physics::PhysicsWorld& physics,
                        const glm::vec3& position, float heading)
        {
            if (const Solid* solid = registry.try_get<const Solid>(entity); solid != nullptr)
                physics.SetPlace(solid->bodies.front(), position, heading);
        }

        // It can be hit again and again until it is torn.
        void HitBale(Breakable& thing, Breakable::Piece& piece, const World::Placement& placement, const ShellHit& hit,
                     bool isStruck, Core::RandomGenerator& random, FlyingDebris& debris)
        {
            constexpr float PushSpeed = 3.0f; // In meters per second

            if (!piece.isLoose)
                Break(piece, placement, Blow{}, random);
            if (piece.bale.isTorn)
                return;

            const Blow blow = CalculateBlow(hit, GetGroundPlace(piece.state.position));
            Push(piece.bale, blow.direction, PushSpeed * blow.nearness);
            piece.bale.isTorn = isStruck;
            ThrowSplinters(thing.breakage.splinterColor, isStruck ? thing.breakage.splinterCount : 5, piece.state.position,
                           blow.direction * PushSpeed, random, debris);
        }

        // From the axes of the node to the world. It grows out of the middle of its lowest side.
        glm::mat4 PoseHeap(const Breakable::Piece& piece, const glm::vec3& scale, float interpolationFactor)
        {
            constexpr glm::vec3 Growth(1.5f, 0.2f, 1.5f);

            const glm::vec3 position = glm::mix(piece.previousState.position, piece.state.position, interpolationFactor);
            const float collapse = glm::mix(piece.previousState.collapse, piece.state.collapse, interpolationFactor);
            const glm::vec3 lowest = piece.part.middle - glm::vec3(0.0f, piece.part.halfSize.y, 0.0f);

            return glm::scale(glm::translate(glm::mat4(1.0f), position), scale * (1.0f + Growth * collapse)) *
                   glm::translate(glm::mat4(1.0f), -lowest);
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
            if (part.kind == BreakablePart::Kind::Separate || part.kind == BreakablePart::Kind::Fixed ||
                part.kind == BreakablePart::Kind::Heap)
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
        if (thing.breakage.hitsToBreak > 0)
            return thing.hitCount >= thing.breakage.hitsToBreak;

        return std::ranges::any_of(thing.pieces, [](const Breakable::Piece& piece)
                                   { return piece.isLoose && piece.part.kind != BreakablePart::Kind::Separate; });
    }

    std::optional<Physics::Box> FindTarget(const Breakable& thing, const World::Placement& placement)
    {
        constexpr float MinSize = 0.15f; // In meters: a fence is thin

        if (thing.touchHalfSize == glm::vec2(0.0f))
            return std::nullopt;

        const glm::vec4 middle(thing.touchMiddle.x, 0.0f, thing.touchMiddle.y, 1.0f);

        return Physics::Box{
            .position = glm::vec3(CreateTransform(placement) * middle),
            .size = glm::max(thing.touchHalfSize * 2.0f * placement.scale.x, glm::vec2(MinSize)),
            .heading = placement.heading,
        };
    }

    std::vector<Hull> CollectRollingBales(const entt::registry& registry)
    {
        std::vector<Hull> hulls;
        for (const auto [entity, thing] : registry.view<const Breakable>().each())
        {
            const bool isBale = !thing.pieces.empty() && thing.pieces.front().part.kind == BreakablePart::Kind::Bale;
            if (isBale && thing.pieces.front().isLoose && !thing.pieces.front().bale.isTorn)
                hulls.push_back(CreateHull(entity, thing.pieces.front().bale));
        }

        return hulls;
    }

    void BreakThings(entt::registry& registry, Physics::PhysicsWorld& physics, const World::GroundMap& ground, float seconds,
                     Core::RandomGenerator& random, FlyingDebris& debris)
    {
        PushBales(registry, physics);
        const std::vector<Hull> hulls = CollectHulls(registry);
        std::vector<Hull> breakers = hulls;
        breakers.append_range(CollectRollingBales(registry));
        for (const auto [entity, thing, placement] : registry.view<Breakable, const World::Placement>().each())
        {
            MoveHeap(thing, ground);
            for (Breakable::Piece& piece : thing.pieces)
                if (piece.isLoose && piece.part.kind != BreakablePart::Kind::Heap)
                    MoveLoosePiece(piece, thing.breakage, hulls, physics, ground, seconds, random, debris);

            if (const Breakable::Piece* piece = FindBale(thing); piece != nullptr && piece->isLoose && !piece->bale.isResting)
            {
                const RollingBale& bale = piece->bale;
                MoveTarget(registry, entity, physics, bale.position, std::atan2(-bale.axis.z, bale.axis.x));
                if (bale.isTorn)
                    RemoveObstacles(registry, entity, physics, true);
            }

            if (thing.breakage.hitsToBreak > 0)
                continue;

            const glm::mat4 transform = CreateTransform(placement);
            for (const Hull& hull : breakers)
            {
                // Most tanks are far away from most things.
                constexpr float Margin = 0.2f; // In meters
                const float reach = glm::length(hull.halfSize) + thing.reach * placement.scale.x + Margin;
                if (glm::distance(hull.middle, GetGroundPlace(placement.position)) > reach || hull.tank == entity)
                    continue;

                // What breaks together slows a bale down only once.
                const bool isTouchingThing =
                    !IsBroken(thing) && IsTouchingThing(hull, thing, transform) && CanBreak(registry, hull, false);
                for (Breakable::Piece& piece : thing.pieces)
                {
                    if (piece.isLoose || piece.part.kind == BreakablePart::Kind::Fixed ||
                        piece.part.kind == BreakablePart::Kind::Heap)
                        continue;

                    const bool isSeparate = piece.part.kind == BreakablePart::Kind::Separate;
                    if (!(isSeparate ? IsTouchingPart(hull, piece.part, transform) && CanBreak(registry, hull, true)
                                     : isTouchingThing))
                        continue;

                    Break(piece, placement, CalculateBlow(hull, GetGroundPlace(FindMiddle(piece.part, transform))), random);
                    ThrowSplinters(thing.breakage.splinterColor, thing.breakage.splinterCount, piece.state.position,
                                   hull.velocity, random, debris);
                    registry.emplace_or_replace<World::Pose>(entity);
                    if (!isSeparate && piece.part.kind != BreakablePart::Kind::Bale)
                        RemoveObstacles(registry, entity, physics, true);
                }
            }
        }
    }

    void HitThings(entt::registry& registry, Physics::PhysicsWorld& physics, const ShellHit& hit,
                   Core::RandomGenerator& random, FlyingDebris& debris)
    {
        constexpr float Reach = 1.2f;         // In meters
        constexpr float SplinterSpeed = 2.0f; // In meters per second

        const glm::vec2 place = GetGroundPlace(hit.position);
        const entt::entity struck = FindSolid(registry, hit.body);
        for (const auto [entity, thing, placement] : registry.view<Breakable, const World::Placement>().each())
        {
            const bool isStruck = entity == struck;
            if (Breakable::Piece* bale = FindBale(thing); bale != nullptr)
            {
                const glm::vec2 middle =
                    GetGroundPlace(bale->isLoose ? bale->state.position : FindMiddle(bale->part, CreateTransform(placement)));
                if (isStruck || glm::distance(middle, place) < Reach + bale->part.halfSize.x)
                {
                    HitBale(thing, *bale, placement, hit, isStruck, random, debris);
                    registry.emplace_or_replace<World::Pose>(entity);
                }
                continue;
            }

            const glm::mat4 transform = CreateTransform(placement);
            const auto breakPiece = [&](Breakable::Piece& piece)
            {
                const Blow blow = CalculateBlow(hit, GetGroundPlace(FindMiddle(piece.part, transform)));
                Break(piece, placement, blow, random);
                ThrowSplinters(thing.breakage.splinterColor, thing.breakage.splinterCount, piece.state.position,
                               blow.direction * SplinterSpeed, random, debris);
                registry.emplace_or_replace<World::Pose>(entity);
            };

            const bool isBarrier = thing.breakage.hitsToBreak > 0;
            if (isBarrier)
            {
                if (!isStruck || IsBroken(thing))
                    continue;

                ++thing.hitCount;
                if (!IsBroken(thing))
                {
                    if (Breakable::Piece* top = FindTop(thing, transform, place); top != nullptr)
                        breakPiece(*top);
                    continue;
                }
            }

            const bool isTouched = isStruck || CalculateDistance(thing, placement, place) < Reach;
            for (Breakable::Piece& piece : thing.pieces)
            {
                if (piece.isLoose || piece.part.kind == BreakablePart::Kind::Fixed)
                    continue;

                const bool isAlone = piece.part.kind == BreakablePart::Kind::Separate && !isBarrier;
                const bool isNear = glm::distance(GetGroundPlace(FindMiddle(piece.part, transform)), place) < Reach;
                if (isAlone ? isNear : isTouched)
                    breakPiece(piece);
            }
            if (isTouched)
                RemoveObstacles(registry, entity, physics, true);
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
                else if (piece.part.kind == BreakablePart::Kind::Heap)
                    pose.nodeTransforms.push_back(toModel * PoseHeap(piece, placement.scale, interpolationFactor));
                else
                    pose.nodeTransforms.push_back(toModel * PoseLoosePiece(piece, placement.scale, interpolationFactor));
        }
    }

    void ResetBreakables(entt::registry& registry, Physics::PhysicsWorld& physics)
    {
        for (const auto [entity, thing, placement] : registry.view<Breakable, const World::Placement>().each())
        {
            if (IsBroken(thing))
                RemoveObstacles(registry, entity, physics, false);
            if (const Breakable::Piece* bale = FindBale(thing); bale != nullptr && bale->isLoose)
                if (const std::optional<Physics::Box> target = FindTarget(thing, placement); target.has_value())
                    MoveTarget(registry, entity, physics, target->position, target->heading);

            thing.hitCount = 0;
            for (Breakable::Piece& piece : thing.pieces)
                piece = Breakable::Piece{.part = piece.part};
            registry.remove<World::Pose>(entity);
            if (World::Appearance* appearance = registry.try_get<World::Appearance>(entity); appearance != nullptr)
                appearance->windShare = 1.0f;
        }
    }
}
