#include "Gameplay/TankDamage.h"

#include "Gameplay/Fires.h"
#include "Gameplay/LooseParts.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankWreck.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        bool IsFromPlayer(const entt::registry& registry, const ShellHit& hit)
        {
            for (const auto [player, number, body] : registry.view<const Player, const Physics::BodyHandle>().each())
                if (body == hit.shooter)
                    return true;

            return false;
        }

        // A shell knows only the flat box of the tank. Here its way goes on to the real armor.
        ArmorPlace FindHitPlace(const entt::registry& registry, entt::entity tank, const ShellHit& hit)
        {
            // Lower and higher there is not much armor at the sides, in meters above the ground.
            constexpr float MinHeight = 0.95f;
            constexpr float MaxHeight = 1.45f;
            constexpr float RunUp = 2.0f; // In meters

            glm::vec3 origin = hit.position - hit.direction * RunUp;
            origin.y = glm::clamp(hit.position.y, MinHeight, MaxHeight);
            const glm::mat4 toModel = glm::inverse(World::CalculateTransform(registry, tank, 1.0f));

            return FindArmorPlace(*registry.get<TankRig>(tank).shape, registry.get<World::Pose>(tank).nodeTransforms,
                                  glm::vec3(toModel * glm::vec4(origin, 1.0f)),
                                  glm::normalize(glm::vec3(toModel * glm::vec4(hit.direction, 0.0f))));
        }

        // The road wheel next to the hole.
        std::size_t FindNearestWheel(const entt::registry& registry, entt::entity tank, const glm::vec3& place)
        {
            const TankRig& rig = registry.get<TankRig>(tank);
            const glm::mat4 transform = World::CalculateTransform(registry, tank, 1.0f);
            std::size_t nearest = rig.wheels.front().node;
            float distance = std::numeric_limits<float>::max();
            for (const TankRig::Wheel& wheel : rig.wheels)
                if (const float wheelDistance = glm::distance(place, glm::vec3(transform * rig.restTransforms[wheel.node][3]));
                    wheelDistance < distance)
                {
                    distance = wheelDistance;
                    nearest = wheel.node;
                }

            return nearest;
        }

        // Every part flies away from the tank on the side where it was: never through the hull or the turret, and not so fast
        // that nobody sees where it comes from.
        void LoseParts(entt::registry& registry, entt::entity tank, const ShellHit& hit, Core::RandomGenerator& random)
        {
            const auto generate = [&](float low, float high) { return random.Generate(low, high); };
            const TankRig& rig = registry.get<TankRig>(tank);
            const float heading = registry.get<World::Placement>(tank).heading;
            const glm::vec3 right(std::cos(heading), 0.0f, -std::sin(heading));
            const glm::vec3 backwards(std::sin(heading), 0.0f, std::cos(heading));

            // Turns like a wheel that rolls outwards over the ground.
            const auto tearOff = [&](std::size_t node, const glm::vec3& outside, float speed, float upwardSpeed)
            {
                const glm::vec3 velocity = outside * speed + backwards * generate(-0.6f, 0.6f) + right * generate(-0.4f, 0.4f);
                const glm::vec3 spin = glm::cross(glm::vec3(0.0f, 1.0f, 0.0f), outside) * generate(3.0f, 6.0f);
                TearOff(registry, tank, node, velocity + glm::vec3(0.0f, upwardSpeed, 0.0f), spin);
            };

            const std::size_t roadWheel = FindNearestWheel(registry, tank, hit.position);
            const float side = rig.restTransforms[roadWheel][3].x < 0.0f ? -1.0f : 1.0f;
            tearOff(roadWheel, right * side, generate(3.0f, 4.0f), generate(2.4f, 3.4f));
            if (rig.spareWheel.has_value())
                tearOff(*rig.spareWheel, backwards, generate(2.2f, 3.0f), generate(4.5f, 5.5f));
        }
    }

    float GetFullHealth(EnemyKind kind)
    {
        switch (kind)
        {
            case EnemyKind::Scout:
                return 2.0f * ShellDamage;
            case EnemyKind::Grunt:
                return 3.0f * ShellDamage;
        }

        std::unreachable();
    }

    TankDamage CreateTankDamage(EnemyKind kind)
    {
        constexpr float SlowShare = 0.5f;

        const float health = GetFullHealth(kind);

        return TankDamage{.health = health, .slowHealth = health * SlowShare};
    }

    entt::entity DamageTank(entt::registry& registry, const ShellHit& hit, Core::RandomGenerator& random)
    {
        constexpr float MarkRadius = 0.25f; // In meters
        constexpr float SlowSpeedShare = 0.55f;

        const entt::entity tank = FindSolid(registry, hit.body);
        if (tank == entt::null || !registry.all_of<TankDamage>(tank))
            return entt::null;

        // A wreck only gets another hole.
        constexpr std::size_t MaxWreckMarkCount = 12;
        const bool isWreck = registry.all_of<TankWreck>(tank);
        if (isWreck ? registry.get<World::HitMarks>(tank).marks.size() >= MaxWreckMarkCount : !IsFromPlayer(registry, hit))
            return entt::null;

        const ArmorPlace place = FindHitPlace(registry, tank, hit);
        registry.get_or_emplace<World::HitMarks>(tank).marks.push_back(
            Renderer::HitMark{.position = place.position,
                              .radius = MarkRadius * random.Generate(0.9f, 1.1f),
                              .node = static_cast<std::uint32_t>(place.node),
                              .seed = random.Generate(0.0f, 1.0f),
                              .burnt = 0.25f});

        if (isWreck)
            return entt::null;

        TankDamage& damage = registry.get<TankDamage>(tank);
        damage.health -= ShellDamage;
        if (damage.health <= 0.0f)
            return tank;

        if (TankDrive* drive = registry.try_get<TankDrive>(tank); drive != nullptr && damage.health <= damage.slowHealth)
            drive->damageSpeedShare = SlowSpeedShare;
        if (!damage.isAntennaBent)
            LoseParts(registry, tank, hit, random);
        damage.isAntennaBent = true;
        registry.get_or_emplace<Burning>(tank).fires.push_back(Fire{.node = place.node,
                                                                    .place = place.position,
                                                                    .height = 1.35f,
                                                                    .radius = 0.26f,
                                                                    .strongTime = 2.0f,
                                                                    .weakTime = 1.3f,
                                                                    .smokeTime = 120.0f,
                                                                    .seed = random.Generate(0.0f, 1.0f)});

        return entt::null;
    }

    void PoseDamage(entt::registry& registry)
    {
        constexpr float AntennaBend = glm::radians(58.0f);
        constexpr glm::vec3 BendAxis(0.77f, 0.0f, 0.64f);

        for (const auto [tank, damage, rig, pose] : registry.view<const TankDamage, const TankRig, World::Pose>().each())
            if (damage.isAntennaBent && rig.antenna.has_value())
                pose.nodeTransforms[*rig.antenna] = glm::rotate(pose.nodeTransforms[*rig.antenna], AntennaBend, BendAxis);
    }
}
