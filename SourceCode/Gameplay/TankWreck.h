#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/DrivingMap.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/TankRig.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/TrackPrint.h"
#include "World/Components.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // How a tank ends.
    enum class WreckKind
    {
        LostTurret,  // The turret flies away from the side that was hit and lies beside the hull, whose inside burns
        BurntOut,    // The barrel sinks, and flames come out of the hatch and the engine
        TurnedOver,  // The side that was hit is lifted until the tank lies on its roof
        BrokenTrack, // It loses a track, rolls on a little and turns, and the engine burns
    };

    // A component of what is left of a tank. Tanks and shells are stopped by its hull, but not by a turret that has come off.
    // At first its movement depends on nothing but its age: whoever stands in its way is pushed aside. Then it stays there
    // until the level ends, but tanks can push it away. If that does not work because something holds it, it sinks into the
    // ground, so no wreck ever closes a way.
    struct TankWreck
    {
        WreckKind kind = WreckKind::BurntOut;
        float age = 0.0f; // In seconds
        float previousAge = 0.0f;

        // How the tank was at its end.
        glm::vec3 position{0.0f};
        float heading = 0.0f;
        World::Lean lean;
        std::array<float, SideCount> distances{}; // Of the tracks
        float turretTurn = 0.0f;
        HullTilt tilt;

        // How far the wreck moves, along the ground.
        glm::vec3 way{0.0f};
        float turn = 0.0f; // In radians
        float roll = 0.0f; // Of a tank that lies on its roof
        float turretMovement = 0.0f;

        // Something that flies from one place to another one.
        struct Flight
        {
            glm::vec3 start{0.0f};
            glm::quat startRotation = glm::identity<glm::quat>();
            glm::vec3 end{0.0f};
            glm::quat endRotation = glm::identity<glm::quat>();
        };

        std::optional<Flight> turret;
        std::size_t brokenSide = LeftSide;
        std::vector<Flight> links; // In their order on the ground, from the front on
        std::vector<std::size_t> linkNodes;

        // Where it hardly moves although tanks push it, and for how many seconds they have done so.
        glm::vec3 jamPlace{0.0f};
        float jamTime = 0.0f;

        bool isSinking = false; // Nobody can push it then, and it stops the others until it is low enough
        float sinkingTime = 0.0f;
        float depth = 0.0f; // In meters
        float previousDepth = 0.0f;
    };

    // Which ends are possible for the tank: a turret flies off only if the model shows what is below it, a tank that stands
    // does not lose its track, and one that was hit from the front or from behind does not turn over. The kind of the last
    // wreck is left out, so the same end never comes twice in a row.
    [[nodiscard]] std::vector<WreckKind> FindWreckKinds(const entt::registry& registry, entt::entity tank,
                                                        const glm::vec3& shellDirection, std::optional<WreckKind> lastKind);

    // Replaces the tank by its wreck. The tank must be posed.
    entt::entity WreckTank(entt::registry& registry, Physics::PhysicsWorld& physics, entt::entity tank, const ShellHit& hit,
                           WreckKind kind, const World::GroundMap& ground, Core::RandomGenerator& random);

    // One tick, after the step of the physics. A turret that falls onto the ground leaves a print, and so does a wreck that is
    // pushed over the ground or sinks into it.
    void MoveWrecks(entt::registry& registry, Physics::PhysicsWorld& physics, const World::GroundMap& ground, float seconds,
                    std::vector<Renderer::TrackPrint>& prints);

    // For a new start of the level.
    void RemoveWrecks(entt::registry& registry, Physics::PhysicsWorld& physics, DrivingMap& map);

    void PoseWrecks(entt::registry& registry, float interpolationFactor);
}
