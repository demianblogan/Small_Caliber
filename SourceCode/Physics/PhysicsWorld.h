#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>
#include <span>

namespace SmallCaliber::Physics
{
    // A rectangle on the ground. Places and headings are those of the world: in meters and radians, see World::Placement. The
    // physics is flat, so heights are ignored and returned as 0.
    struct Box
    {
        glm::vec3 position{0.0f};
        glm::vec2 size{1.0f}; // Along X and along Z, before the turn
        float heading = 0.0f;
    };

    // Whether something that flies as high as a barrel gets over an obstacle.
    enum class ObstacleHeight
    {
        Low,   // A stump, the bank of deep water
        Cover, // Sandbags: a shell hits them, but a crew sees over them, and who is close to them fires over them
        High,
    };

    // A thing that moves, as a component of its entity. It is made by PhysicsWorld::AddMovingBox().
    struct BodyHandle
    {
        std::uint64_t value = 0;

        bool operator==(const BodyHandle&) const = default;
    };

    // Where a moving thing is and how it really moves: after a collision this is not what was ordered.
    struct BodyState
    {
        glm::vec3 position{0.0f};
        float heading = 0.0f;
        glm::vec3 velocity{0.0f}; // In meters per second
    };

    // Where a straight way meets something.
    struct Hit
    {
        glm::vec3 position{0.0f};
        glm::vec3 side{0.0f, 0.0f, 1.0f}; // The direction in which the side of the thing looks, with the length 1
        BodyHandle body;
    };

    // Finds out what collides in a level and keeps things out of each other. Hides Box2D from the rest of the game.
    class PhysicsWorld
    {
    public:
        PhysicsWorld();

        PhysicsWorld(const PhysicsWorld&) = delete;
        PhysicsWorld& operator=(const PhysicsWorld&) = delete;

        PhysicsWorld(PhysicsWorld&& other) noexcept;
        PhysicsWorld& operator=(PhysicsWorld&& other) noexcept;

        ~PhysicsWorld();

        // Something that never moves.
        BodyHandle AddObstacle(const Box& box, ObstacleHeight height = ObstacleHeight::High);

        // The same, but round, like the trunk of a tree. The radius is in meters.
        BodyHandle AddRoundObstacle(const glm::vec3& position, float radius, ObstacleHeight height = ObstacleHeight::High);

        // Something light that only shells meet. Whatever drives gets through it as if it was not there. With the height Cover
        // it is found by FindCover().
        BodyHandle AddTarget(const Box& box, ObstacleHeight height = ObstacleHeight::High);

        // A low one with any shape: the points X and Z of a closed line around it, at least four.
        void AddOutline(std::span<const glm::vec2> points);

        // A closed line that nothing on the ground can leave, shells fly over it: the points X and Z of its corners, at least
        // three, in either direction.
        void AddBorder(std::span<const glm::vec2> corners);

        // Takes an obstacle or a target away for a time, or brings it back.
        void SetObstacleActive(BodyHandle obstacle, bool isActive);

        // Something that drives by itself, like a tank. It slides along obstacles without friction, and a collision hardly
        // turns it: where it points is decided by whoever drives it.
        [[nodiscard]] BodyHandle AddMovingBox(const Box& box);

        // Nobody may use the handle any more.
        void Remove(BodyHandle body);

        // Orders how to move in the next step. The turn is in radians per second, counter-clockwise when seen from above.
        // Without a speed and a turn the thing holds its place, and no other one can push it away.
        void SetMovement(BodyHandle body, const glm::vec3& velocity, float turnSpeed);

        // For something that nobody drives any more, like a wreck: the others can push it in the next step, but it slows them
        // down, and a push beside its middle turns it. The ground stops it as soon as nobody pushes.
        void LetBePushed(BodyHandle body);

        // Puts it there at once, standing still.
        void SetPlace(BodyHandle body, const glm::vec3& position, float heading);

        // Moves everything for one tick.
        void Step(float seconds);

        [[nodiscard]] BodyState GetState(BodyHandle body) const;

        // Looks for an obstacle on the straight way between two points. Returns the direction in which its side looks, or
        // nothing if the way is free. Moving boxes and targets do not count.
        [[nodiscard]] std::optional<glm::vec3> FindObstacle(const glm::vec3& from, const glm::vec3& to) const;

        // Whether one tank can see another one there. Only high obstacles are in the way: everybody looks over low ones and
        // targets, and between tanks.
        [[nodiscard]] bool IsSightFree(const glm::vec3& from, const glm::vec3& to) const;

        // Looks for the first thing on the straight way between two points that stops a shell: a high obstacle or a moving
        // box or a target, but not the one that has fired.
        [[nodiscard]] std::optional<Hit> FindHit(const glm::vec3& from, const glm::vec3& to, BodyHandle ignored) const;
        [[nodiscard]] std::optional<Hit> FindHit(const glm::vec3& from, const glm::vec3& to,
                                                 std::span<const BodyHandle> ignored) const;

        // Everything of the height Cover on this way, in any order.
        [[nodiscard]] std::vector<Hit> FindCover(const glm::vec3& from, const glm::vec3& to) const;

    private:
        std::uint32_t m_world = 0; // The number that Box2D gave to its world, 0 if there is none
    };
}
