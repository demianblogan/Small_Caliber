#include "Physics/PhysicsWorld.h"

#include <box2d/box2d.h>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace SmallCaliber::Physics
{
    namespace
    {
        // Box2D gives everything else the first bit.
        constexpr std::uint64_t MovingCategory = 2;
        constexpr std::uint64_t LowCategory = 4;
        constexpr std::uint64_t TargetCategory = 8;
        constexpr std::uint64_t CoverCategory = 16;
        constexpr std::uint64_t LightCoverCategory = 32; // A target like a fence

        b2ShapeDef CreateObstacleDefinition(ObstacleHeight height)
        {
            b2ShapeDef definition = b2DefaultShapeDef();
            if (height == ObstacleHeight::Low)
                definition.filter.categoryBits = LowCategory;
            if (height == ObstacleHeight::Cover)
                definition.filter.categoryBits = CoverCategory;

            return definition;
        }

        // Box2D has Y instead of -Z. Seen from above, its angles then grow counter-clockwise, too.
        b2Vec2 ToBox2D(const glm::vec3& vector)
        {
            return b2Vec2{vector.x, -vector.z};
        }

        glm::vec3 FromBox2D(b2Vec2 vector)
        {
            return glm::vec3(vector.x, 0.0f, -vector.y);
        }

        // The functions of Box2D for angles are faster, but less exact.
        b2Rot ToRotation(float heading)
        {
            return b2Rot{.c = std::cos(heading), .s = std::sin(heading)};
        }

        b2BodyId AddBody(std::uint32_t world, const Box& box, b2BodyType type)
        {
            b2BodyDef definition = b2DefaultBodyDef();
            definition.type = type;
            definition.position = ToBox2D(box.position);
            definition.rotation = ToRotation(box.heading);
            definition.enableSleep = false; // Things that move get a new order in every tick

            return b2CreateBody(b2LoadWorldId(world), &definition);
        }

        // How hard it is for others to push or turn a moving box, compared with a real one of its size.
        void SetMass(b2BodyId body, float massFactor, float turnResistance)
        {
            b2Body_UpdateMassFromShapes(body);
            b2MassData mass = b2Body_GetMassData(body);
            mass.mass *= massFactor;
            mass.rotationalInertia *= turnResistance * massFactor;
            b2Body_SetMassData(body, mass);
        }

        void SetDrivenMass(b2BodyId body, bool isResting)
        {
            constexpr float TurnResistance = 8.0f;

            // Nobody pushes a box away that has no order to move: for the others it is as heavy as a rock.
            constexpr float RestingFactor = 1000.0f;

            SetMass(body, isResting ? RestingFactor : 1.0f, TurnResistance);
        }

        // The side of a closed line that stops things. From the other one they pass through.
        enum class SolidSide
        {
            Inner,
            Outer,
        };

        void AddClosedLine(std::uint32_t world, std::span<const glm::vec2> points, SolidSide solidSide)
        {
            std::vector<b2Vec2> line;
            float doubledArea = 0.0f; // Above 0 if the line runs counter-clockwise
            for (std::size_t index = 0; index < points.size(); ++index)
            {
                const b2Vec2 point = ToBox2D(glm::vec3(points[index].x, 0.0f, points[index].y));
                const glm::vec2& following = points[(index + 1) % points.size()];
                doubledArea += b2Cross(point, ToBox2D(glm::vec3(following.x, 0.0f, following.y)));
                line.push_back(point);
            }
            // The solid side of a line in Box2D is at the right of its direction.
            if ((doubledArea > 0.0f) != (solidSide == SolidSide::Outer))
                std::ranges::reverse(line);

            b2ChainDef definition = b2DefaultChainDef();
            definition.points = line.data();
            definition.pointCount = static_cast<int>(line.size());
            definition.isLoop = true;
            definition.filter.categoryBits = LowCategory;
            b2CreateChain(AddBody(world, Box{}, b2_staticBody), &definition);
        }
    }

    PhysicsWorld::PhysicsWorld()
    {
        b2WorldDef definition = b2DefaultWorldDef();
        definition.gravity = b2Vec2{0.0f, 0.0f}; // Seen from above, nothing falls
        m_world = b2StoreWorldId(b2CreateWorld(&definition));
        assert(m_world != 0);
    }

    PhysicsWorld::PhysicsWorld(PhysicsWorld&& other) noexcept
        : m_world(std::exchange(other.m_world, 0))
    {}

    PhysicsWorld& PhysicsWorld::operator=(PhysicsWorld&& other) noexcept
    {
        // The other object destroys what this one had.
        std::swap(m_world, other.m_world);

        return *this;
    }

    PhysicsWorld::~PhysicsWorld()
    {
        if (m_world != 0)
            b2DestroyWorld(b2LoadWorldId(m_world));
    }

    BodyHandle PhysicsWorld::AddObstacle(const Box& box, ObstacleHeight height)
    {
        const b2BodyId body = AddBody(m_world, box, b2_staticBody);
        const b2ShapeDef definition = CreateObstacleDefinition(height);
        const b2Polygon shape = b2MakeBox(box.size.x * 0.5f, box.size.y * 0.5f);
        b2CreatePolygonShape(body, &definition, &shape);

        return BodyHandle{b2StoreBodyId(body)};
    }

    BodyHandle PhysicsWorld::AddRoundObstacle(const glm::vec3& position, float radius, ObstacleHeight height)
    {
        const b2BodyId body = AddBody(m_world, Box{.position = position}, b2_staticBody);
        const b2ShapeDef definition = CreateObstacleDefinition(height);
        const b2Circle shape{.center = b2Vec2{0.0f, 0.0f}, .radius = radius};
        b2CreateCircleShape(body, &definition, &shape);

        return BodyHandle{b2StoreBodyId(body)};
    }

    BodyHandle PhysicsWorld::AddTarget(const Box& box, ObstacleHeight height)
    {
        const b2BodyId body = AddBody(m_world, box, b2_staticBody);
        b2ShapeDef definition = b2DefaultShapeDef();
        definition.filter.categoryBits = height == ObstacleHeight::Cover ? LightCoverCategory : TargetCategory;
        definition.filter.maskBits = b2DefaultQueryFilter().categoryBits; // So only rays find it
        const b2Polygon shape = b2MakeBox(box.size.x * 0.5f, box.size.y * 0.5f);
        b2CreatePolygonShape(body, &definition, &shape);

        return BodyHandle{b2StoreBodyId(body)};
    }

    void PhysicsWorld::SetObstacleActive(BodyHandle obstacle, bool isActive)
    {
        const b2BodyId id = b2LoadBodyId(obstacle.value);
        if (isActive)
            b2Body_Enable(id);
        else
            b2Body_Disable(id);
    }

    void PhysicsWorld::AddOutline(std::span<const glm::vec2> points)
    {
        assert(points.size() >= 4);

        AddClosedLine(m_world, points, SolidSide::Outer);
    }

    void PhysicsWorld::AddBorder(std::span<const glm::vec2> corners)
    {
        assert(corners.size() >= 3);

        // Box2D wants at least four points, so a triangle gets one more in the middle of a side.
        std::vector<glm::vec2> points(corners.begin(), corners.end());
        if (points.size() == 3)
            points.push_back((points.back() + points.front()) * 0.5f);

        AddClosedLine(m_world, points, SolidSide::Inner);
    }

    BodyHandle PhysicsWorld::AddMovingBox(const Box& box)
    {
        // Round corners slip past the edges of obstacles instead of catching on them.
        constexpr float CornerRadius = 0.15f;

        const b2BodyId body = AddBody(m_world, box, b2_dynamicBody);
        b2ShapeDef definition = b2DefaultShapeDef();
        definition.material.friction = 0.0f;
        definition.filter.categoryBits = MovingCategory;
        const b2Polygon shape =
            b2MakeRoundedBox(box.size.x * 0.5f - CornerRadius, box.size.y * 0.5f - CornerRadius, CornerRadius);
        b2CreatePolygonShape(body, &definition, &shape);

        SetDrivenMass(body, true);

        return BodyHandle{b2StoreBodyId(body)};
    }

    void PhysicsWorld::Remove(BodyHandle body)
    {
        b2DestroyBody(b2LoadBodyId(body.value));
    }

    void PhysicsWorld::SetMovement(BodyHandle body, const glm::vec3& velocity, float turnSpeed)
    {
        const b2BodyId id = b2LoadBodyId(body.value);
        SetDrivenMass(id, velocity == glm::vec3(0.0f) && turnSpeed == 0.0f);
        b2Body_SetLinearVelocity(id, ToBox2D(velocity));
        b2Body_SetAngularVelocity(id, turnSpeed);
    }

    void PhysicsWorld::LetBePushed(BodyHandle body)
    {
        // A tank shares its speed with the thing in every tick and loses it again to the ground.
        constexpr float MassFactor = 0.85f;
        constexpr float TurnResistance = 1.5f;

        const b2BodyId id = b2LoadBodyId(body.value);
        SetMass(id, MassFactor, TurnResistance);
        b2Body_SetLinearVelocity(id, b2Vec2{0.0f, 0.0f});
        b2Body_SetAngularVelocity(id, 0.0f);
    }

    void PhysicsWorld::SetPlace(BodyHandle body, const glm::vec3& position, float heading)
    {
        b2Body_SetTransform(b2LoadBodyId(body.value), ToBox2D(position), ToRotation(heading));
        SetMovement(body, glm::vec3(0.0f), 0.0f);
    }

    void PhysicsWorld::Step(float seconds)
    {
        constexpr int SubstepCount = 4; // Recommended by Box2D
        b2World_Step(b2LoadWorldId(m_world), seconds, SubstepCount);
    }

    BodyState PhysicsWorld::GetState(BodyHandle body) const
    {
        const b2BodyId id = b2LoadBodyId(body.value);
        const b2Rot rotation = b2Body_GetRotation(id);

        return BodyState{.position = FromBox2D(b2Body_GetPosition(id)),
                         .heading = std::atan2(rotation.s, rotation.c),
                         .velocity = FromBox2D(b2Body_GetLinearVelocity(id))};
    }

    std::optional<glm::vec3> PhysicsWorld::FindObstacle(const glm::vec3& from, const glm::vec3& to) const
    {
        b2QueryFilter filter = b2DefaultQueryFilter();
        filter.maskBits = ~(MovingCategory | TargetCategory | LightCoverCategory);
        const b2RayResult result = b2World_CastRayClosest(b2LoadWorldId(m_world), ToBox2D(from), ToBox2D(to - from), filter);
        if (!result.hit)
            return std::nullopt;

        return FromBox2D(result.normal);
    }

    bool PhysicsWorld::IsSightFree(const glm::vec3& from, const glm::vec3& to) const
    {
        b2QueryFilter filter = b2DefaultQueryFilter();
        filter.maskBits = ~(LowCategory | CoverCategory | MovingCategory | TargetCategory | LightCoverCategory);

        return !b2World_CastRayClosest(b2LoadWorldId(m_world), ToBox2D(from), ToBox2D(to - from), filter).hit;
    }

    std::optional<Hit> PhysicsWorld::FindHit(const glm::vec3& from, const glm::vec3& to, BodyHandle ignored) const
    {
        return FindHit(from, to, std::span(&ignored, 1));
    }

    std::optional<Hit> PhysicsWorld::FindHit(const glm::vec3& from, const glm::vec3& to,
                                             std::span<const BodyHandle> ignored) const
    {
        struct Search
        {
            std::span<const BodyHandle> ignored;
            std::optional<Hit> nearest;
        };

        // The answer tells Box2D how to go on: -1 leaves the shape out, a share of the way looks only for nearer ones.
        const auto examine = [](b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float share, void* context)
        {
            Search& search = *static_cast<Search*>(context);
            const std::uint64_t body = b2StoreBodyId(b2Shape_GetBody(shape));
            if (std::ranges::contains(search.ignored, BodyHandle{body}))
                return -1.0f;

            search.nearest = Hit{.position = FromBox2D(point), .side = FromBox2D(normal), .body = BodyHandle{body}};

            return share;
        };

        Search search{.ignored = ignored, .nearest = std::nullopt};
        b2QueryFilter filter = b2DefaultQueryFilter();
        filter.maskBits = ~LowCategory;
        b2World_CastRay(b2LoadWorldId(m_world), ToBox2D(from), ToBox2D(to - from), filter, examine, &search);

        return search.nearest;
    }

    std::vector<Hit> PhysicsWorld::FindCover(const glm::vec3& from, const glm::vec3& to) const
    {
        // The answer 1 tells Box2D to go on with the whole way.
        const auto collect = [](b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float, void* context)
        {
            static_cast<std::vector<Hit>*>(context)->push_back(Hit{.position = FromBox2D(point),
                                                                   .side = FromBox2D(normal),
                                                                   .body = BodyHandle{b2StoreBodyId(b2Shape_GetBody(shape))}});

            return 1.0f;
        };

        std::vector<Hit> hits;
        b2QueryFilter filter = b2DefaultQueryFilter();
        filter.maskBits = CoverCategory | LightCoverCategory;
        b2World_CastRay(b2LoadWorldId(m_world), ToBox2D(from), ToBox2D(to - from), filter, collect, &hits);

        return hits;
    }
}
