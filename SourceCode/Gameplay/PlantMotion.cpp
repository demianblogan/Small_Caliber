#include "Gameplay/PlantMotion.h"

#include "Gameplay/Breakables.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankHulls.h"
#include "Gameplay/TankRig.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Drops leaves from the edge of the crown: from above, those in the middle would not be seen.
        // The wind is that of a shell, in meters per second.
        void DropLeaves(const PlantTraits& traits, float scale, const glm::vec2& crownMiddle, float crownHeight, int count,
                        const glm::vec2& wind, const World::GroundMap& ground, Core::RandomGenerator& random,
                        FlyingDebris& debris)
        {
            constexpr float HeightOnMeadow = 0.55f; // In meters: most blades end there
            constexpr float HeightOnGround = 0.04f;

            for (; count > 0; --count)
            {
                const float angle = random.Generate(0.0f, 2.0f * std::numbers::pi_v<float>);
                const glm::vec2 way(std::cos(angle), std::sin(angle));
                const glm::vec2 place = crownMiddle + way * (traits.crownRadius * scale * random.Generate(0.55f, 1.05f));
                const glm::vec2 speed = way * random.Generate(0.3f, 1.8f) + wind * random.Generate(0.2f, 1.0f);
                const World::GroundShares shares = ground.Read(place);
                const float height = crownHeight + random.Generate(-0.25f, 0.35f) * traits.crownRadius * scale;
                const float restHeight = glm::mix(HeightOnMeadow, HeightOnGround, shares.dirt + shares.sand);

                debris.Add(FlyingPiece{
                    .kind = Renderer::DebrisPiece::Kind::Leaf,
                    .position = glm::vec3(place.x, std::max(height, restHeight), place.y),
                    .velocity = glm::vec3(speed.x, random.Generate(0.2f, 1.4f), speed.y),
                    .radius = traits.leafRadius * random.Generate(0.8f, 1.2f),
                    .lifeTime = random.Generate(4.0f, 7.0f),
                    .turn = random.Generate(0.0f, 2.0f * std::numbers::pi_v<float>),
                    .turnSpeed = random.Generate(-3.5f, 3.5f),
                    .color = traits.leafColor * random.Generate(0.8f, 1.2f),
                    .seed = random.Generate(0.0f, 1.0f),
                    .restHeight = restHeight,
                });
            }
        }

        // What all functions below need of a plant.
        struct PlantView
        {
            const PlantTraits& traits;
            glm::vec2 position{0.0f};
            float scale = 1.0f;
        };

        void ShakeStandingTree(Plant& plant, const PlantView& view, std::span<const Hull> hulls,
                               const World::GroundMap& ground, float seconds, Core::RandomGenerator& random,
                               FlyingDebris& debris, std::vector<TreeBlow>& blows)
        {
            constexpr float TouchDistance = 0.15f; // In meters
            constexpr float MinLostSpeed = 0.8f;   // In meters per second: a tank that only pushes loses less in a tick
            constexpr float BlowStrength = 0.085f; // In radians per second for every lost meter per second
            constexpr float MaxLeanSpeed = 1.0f;   // In radians per second
            constexpr float LeavesPerSpeed = 2.5f; // For every lost meter per second
            constexpr float Frequency = 10.0f;     // In radians per second
            constexpr float Damping = 0.13f;

            for (const Hull& hull : hulls)
            {
                const bool isTouched =
                    CalculateGap(hull, view.position) < view.traits.trunkRadius * view.scale + TouchDistance;
                if (!isTouched || hull.lostSpeed < MinLostSpeed)
                    continue;

                const glm::vec2 lostVelocity = hull.driveDirection * hull.lostSpeed;
                blows.push_back(TreeBlow{.tank = hull.tank, .lostVelocity = glm::vec3(lostVelocity.x, 0.0f, lostVelocity.y)});

                plant.leanSpeed += lostVelocity * BlowStrength;
                if (const float speed = glm::length(plant.leanSpeed); speed > MaxLeanSpeed)
                    plant.leanSpeed *= MaxLeanSpeed / speed;

                DropLeaves(view.traits, view.scale, view.position, view.traits.crownHeight * view.scale,
                           static_cast<int>(std::ceil(hull.lostSpeed * LeavesPerSpeed)), glm::vec2(0.0f), ground, random,
                           debris);
            }

            plant.leanSpeed -= (plant.shape.lean * Frequency + plant.leanSpeed * 2.0f * Damping) * (Frequency * seconds);
            plant.shape.lean += plant.leanSpeed * seconds;
        }

        // The hull presses on everything that lies below it.
        void CrushLyingTree(Plant& plant, const PlantView& view, std::span<const Hull> hulls)
        {
            constexpr float PressDistance = 0.8f; // In meters
            constexpr int PointCount = 5;

            for (const Hull& hull : hulls)
                for (int point = 1; point <= PointCount; ++point)
                {
                    const float distance = view.traits.height * view.scale * static_cast<float>(point) / PointCount;
                    const float gap = CalculateGap(hull, view.position + plant.fallDirection * distance);
                    plant.shape.crush = std::max(plant.shape.crush, std::clamp(1.0f - gap / PressDistance, 0.0f, 1.0f));
                }
        }

        // The hull that is about to run into a standing small tree fast enough to fell it, or nothing. It has to be found
        // before it touches the trunk: then the physics would already have stopped it.
        const Hull* FindFellingHull(const PlantView& view, std::span<const Hull> hulls, float seconds)
        {
            constexpr float MinSpeed = 3.0f;   // In meters per second. From a standstill a tank needs about 30 cm for it
            constexpr float TicksAhead = 1.5f; // One tick and a little for the acceleration

            const auto found =
                std::ranges::find_if(hulls,
                                     [&](const Hull& hull)
                                     {
                                         Hull next = hull;
                                         next.middle += hull.velocity * (seconds * TicksAhead);

                                         return CalculateApproachSpeed(hull, view.position) >= MinSpeed &&
                                                CalculateGap(next, view.position) < view.traits.trunkRadius * view.scale;
                                     });

            return found != hulls.end() ? &*found : nullptr;
        }

        // Returns true when the tree is gone.
        bool MoveSmallTree(Plant& plant, const PlantView& view, std::span<const Hull> hulls, const World::GroundMap& ground,
                           float seconds, Core::RandomGenerator& random, FlyingDebris& debris, std::vector<TreeBlow>& blows)
        {
            constexpr float BrakingShare = 0.35f; // Of the speed of the tank
            constexpr float BumperHeight = 0.9f;  // In meters
            constexpr float Gravity = 9.8f;
            constexpr float LyingAngle = glm::radians(82.0f);
            constexpr float PressAngle = glm::radians(60.0f);
            constexpr float MaxFallSpeed = 5.0f; // In radians per second
            constexpr float MinHopSpeed = 0.8f;
            constexpr float MinCrashSpeed = 1.2f;
            constexpr float HopShare = 0.18f;
            constexpr float RestTime = 1.4f; // In seconds
            constexpr float SinkTime = 2.6f;
            constexpr int LeafCount = 9;

            const float radius = view.traits.trunkRadius * view.scale;
            if (!plant.isFelled)
            {
                const Hull* const hull = FindFellingHull(view, hulls, seconds);
                if (hull == nullptr)
                {
                    ShakeStandingTree(plant, view, hulls, ground, seconds, random, debris, blows);
                    return false;
                }

                const glm::vec2 lostVelocity = hull->velocity * BrakingShare;
                blows.push_back(TreeBlow{.tank = hull->tank, .lostVelocity = glm::vec3(lostVelocity.x, 0.0f, lostVelocity.y)});

                plant.isFelled = true;
                plant.fallDirection = ChooseFallDirection(*hull, view.position);
                DropLeaves(view.traits, view.scale, view.position, view.traits.crownHeight * view.scale, LeafCount,
                           glm::vec2(0.0f), ground, random, debris);
            }

            float angle = glm::length(plant.shape.lean);
            if (plant.lyingTime == 0.0f)
            {
                // A pole that turns around its foot.
                const float previousAngle = angle;
                plant.fallSpeed += 1.5f * Gravity / (view.traits.height * view.scale) * std::sin(angle + 0.03f) * seconds;
                angle += plant.fallSpeed * seconds;

                // The trunk never is inside of the hull: the bumper pushes it on.
                for (const Hull& hull : hulls)
                    if (CalculateGap(hull, view.position) < radius)
                    {
                        const float way = CalculateWayOut(hull, view.position, plant.fallDirection) + radius;
                        const float pushedAngle =
                            std::min(std::atan(way / BumperHeight), previousAngle + MaxFallSpeed * seconds);
                        if (pushedAngle > angle)
                        {
                            angle = pushedAngle;
                            plant.fallSpeed = std::max(plant.fallSpeed, (angle - previousAngle) / seconds);
                        }
                    }

                if (angle >= LyingAngle)
                {
                    angle = LyingAngle;
                    if (plant.fallSpeed > MinHopSpeed)
                    {
                        // The first time it hits the ground
                        if (plant.fallSpeed > MinCrashSpeed)
                        {
                            const glm::vec2 crown =
                                view.position + plant.fallDirection * (view.traits.crownHeight * view.scale);
                            DropLeaves(view.traits, view.scale, crown, 0.8f, LeafCount, glm::vec2(0.0f), ground, random,
                                       debris);
                        }
                        plant.fallSpeed *= -HopShare;
                    }
                    else
                    {
                        plant.fallSpeed = 0.0f;
                        plant.lyingTime = seconds;
                    }
                }
            }
            else
            {
                plant.lyingTime += seconds;
            }

            plant.shape.lean = plant.fallDirection * angle;
            if (angle > PressAngle)
                CrushLyingTree(plant, view, hulls);

            // Slowly at first.
            const float sinkShare = std::clamp((plant.lyingTime - RestTime) / SinkTime, 0.0f, 1.0f);
            plant.shape.sink = sinkShare * sinkShare * (view.traits.crownRadius * view.scale + 0.9f);

            return sinkShare == 1.0f;
        }

        void CrushBush(Plant& plant, const PlantView& view, std::span<const Hull> hulls, const World::GroundMap& ground,
                       Core::RandomGenerator& random, FlyingDebris& debris)
        {
            constexpr float MaxLean = 0.5f; // In radians
            constexpr float LeafCount = 14.0f;

            const float radius = view.traits.crownRadius * view.scale;
            for (const Hull& hull : hulls)
            {
                const float crush = std::clamp(1.0f - CalculateGap(hull, view.position) / radius, 0.0f, 1.0f);
                if (crush <= plant.shape.crush)
                    continue;

                const auto dropped = static_cast<int>(plant.shape.crush * LeafCount);
                DropLeaves(view.traits, view.scale, view.position, view.traits.crownHeight * view.scale,
                           static_cast<int>(crush * LeafCount) - dropped, glm::vec2(0.0f), ground, random, debris);

                // Away from the hull while it is only at the side, flat when the hull is above.
                plant.shape.crush = crush;
                plant.shape.lean = ChooseFallDirection(hull, view.position) * (MaxLean * 4.0f * crush * (1.0f - crush));
            }
        }

        // On its way back after a blast.
        void SwayBush(Plant& plant, float seconds)
        {
            constexpr float Frequency = 13.0f; // In radians per second
            constexpr float Damping = 0.22f;

            plant.leanSpeed -= (plant.shape.sway * Frequency + plant.leanSpeed * 2.0f * Damping) * (Frequency * seconds);
            plant.shape.sway += plant.leanSpeed * seconds;
        }

        // Turns the vertical axis towards the lean, which has to be in the axes of the model.
        glm::mat4 CreateLean(const glm::vec2& lean)
        {
            const float angle = glm::length(lean);
            if (angle < 0.00001f)
                return glm::mat4(1.0f);

            return glm::rotate(glm::mat4(1.0f), angle, glm::vec3(lean.y, 0.0f, -lean.x) / angle);
        }

        // What presses a plant down also holds it: a bush under a hull, and a tree the more, the farther it has fallen.
        float CalculateWindShare(const Plant& plant, float lean, float crush)
        {
            constexpr float CalmCrush = 0.4f;
            constexpr float CalmLean = glm::radians(60.0f);

            const float fallen = plant.isFelled ? lean / CalmLean : 0.0f;

            return std::clamp(1.0f - std::max(crush / CalmCrush, fallen), 0.0f, 1.0f);
        }
    }

    std::vector<TreeBlow> MovePlants(entt::registry& registry, Physics::PhysicsWorld& physics, const World::GroundMap& ground,
                                     float seconds, Core::RandomGenerator& random, FlyingDebris& debris)
    {
        const std::vector<Hull> hulls = CollectHulls(registry);
        std::vector<Hull> bushCrushers = CollectRollingBales(registry); // Trees stop a bale
        bushCrushers.append_range(hulls);
        std::vector<TreeBlow> blows;
        for (const auto [entity, plant, placement] :
             registry.view<Plant, const World::Placement>(entt::exclude<World::Hidden>).each())
        {
            plant.previousShape = plant.shape;
            const PlantView view{.traits = GetPlantTraits(plant.kind),
                                 .position = glm::vec2(placement.position.x, placement.position.z),
                                 .scale = placement.scale.y};
            switch (view.traits.size)
            {
                case PlantSize::BigTree:
                    ShakeStandingTree(plant, view, hulls, ground, seconds, random, debris, blows);
                    break;
                case PlantSize::SmallTree:
                {
                    const bool wasFelled = plant.isFelled;
                    if (MoveSmallTree(plant, view, hulls, ground, seconds, random, debris, blows))
                        registry.emplace<World::Hidden>(entity);

                    // A standing tree stops the tank in the physics. A falling one leaves its way, so the speed is taken here.
                    if (plant.isFelled && !wasFelled)
                    {
                        physics.SetObstacleActive(plant.obstacle.value(), false);
                        const TreeBlow& blow = blows.back();
                        float& speed = registry.get<TankDrive>(blow.tank).speed;
                        speed -= std::copysign(std::min(glm::length(blow.lostVelocity), std::abs(speed)), speed);
                    }
                    break;
                }
                case PlantSize::Bush:
                    CrushBush(plant, view, bushCrushers, ground, random, debris);
                    SwayBush(plant, seconds);
                    break;
            }
        }

        return blows;
    }

    void PushPlants(entt::registry& registry, std::span<const RunningBlast> blasts, const World::GroundMap& ground,
                    Core::RandomGenerator& random, FlyingDebris& debris)
    {
        // In radians per second, for a blast with the power 1 right next to the plant.
        constexpr float BigTreePush = 0.9f;
        constexpr float SmallTreePush = 1.8f;
        constexpr float BushPush = 7.0f;

        constexpr float MinPower = 0.1f;
        constexpr float LeafCount = 4.0f;

        struct StandingPlant
        {
            glm::vec2 position{0.0f};
            Plant* plant = nullptr;
            float scale = 1.0f;
        };

        if (blasts.empty())
            return;

        // In a battle dozens of blasts run through thousands of plants, so their places are collected side by side first.
        std::vector<StandingPlant> plants;
        for (const auto [entity, plant, placement] :
             registry.view<Plant, const World::Placement>(entt::exclude<World::Hidden>).each())
            if (!plant.isFelled)
                plants.push_back(StandingPlant{.position = glm::vec2(placement.position.x, placement.position.z),
                                               .plant = &plant,
                                               .scale = placement.scale.y});

        for (const RunningBlast& blast : blasts)
            for (const StandingPlant& standing : plants)
            {
                // Almost all plants are somewhere else, so this comes without a square root.
                const glm::vec2 way = standing.position - blast.place;
                const float squaredDistance = glm::dot(way, way);
                if (squaredDistance < blast.previousFront * blast.previousFront ||
                    squaredDistance >= blast.front * blast.front)
                    continue;

                const float power = CalculateBlastPower(blast, standing.position);
                if (power < MinPower)
                    continue;

                Plant& plant = *standing.plant;
                const float distance = std::sqrt(squaredDistance);

                const PlantTraits& traits = GetPlantTraits(plant.kind);
                float push = traits.size == PlantSize::BigTree ? BigTreePush : SmallTreePush;
                if (traits.size == PlantSize::Bush)
                    push = BushPush * (1.0f - plant.shape.crush); // A flat one lies still
                plant.leanSpeed += way / std::max(distance, 0.1f) * (push * power);

                DropLeaves(traits, standing.scale, standing.position, traits.crownHeight * standing.scale,
                           static_cast<int>(LeafCount * power), glm::vec2(0.0f), ground, random, debris);
            }
    }

    void FellTrees(entt::registry& registry, Physics::PhysicsWorld& physics, const ShellHit& hit,
                   const World::GroundMap& ground, Core::RandomGenerator& random, FlyingDebris& debris)
    {
        constexpr float Reach = 1.0f;     // In meters
        constexpr float FallSpeed = 1.1f; // At first, in radians per second
        constexpr int LeafCount = 24;
        constexpr float LeafSpeed = 4.0f; // In meters per second

        const glm::vec2 place(hit.position.x, hit.position.z);
        for (const auto [entity, plant, placement] :
             registry.view<Plant, const World::Placement>(entt::exclude<World::Hidden>).each())
        {
            const PlantTraits& traits = GetPlantTraits(plant.kind);
            if (traits.size != PlantSize::SmallTree || plant.isFelled)
                continue;

            const bool isHit = plant.obstacle == hit.body;
            const glm::vec2 position(placement.position.x, placement.position.z);
            const glm::vec2 way = position - place;
            const float distance = glm::length(way);
            if (!isHit && distance > Reach)
                continue;

            plant.isFelled = true;
            plant.fallDirection = isHit || distance < 0.01f ? glm::vec2(hit.direction.x, hit.direction.z) : way / distance;
            plant.fallSpeed = FallSpeed;
            physics.SetObstacleActive(plant.obstacle.value(), false);
            DropLeaves(traits, placement.scale.y, position, traits.crownHeight * placement.scale.y, LeafCount,
                       plant.fallDirection * LeafSpeed, ground, random, debris);
        }
    }

    void BrushPlants(entt::registry& registry, std::span<const ShellWay> ways, const World::GroundMap& ground,
                     Core::RandomGenerator& random, FlyingDebris& debris)
    {
        constexpr float BushPush = 5.0f; // In radians per second
        constexpr float TreePush = 0.7f;
        constexpr float LeafCount = 26.0f;   // Through the middle
        constexpr float MaxCrush = 0.5f;     // A bush that lies flatter is too low
        constexpr float LeafSpeed = 4.5f;    // In meters per second
        constexpr float ShortestWay = 0.01f; // In meters

        for (const ShellWay& way : ways)
        {
            const glm::vec2 from(way.from.x, way.from.z);
            const glm::vec2 whole = glm::vec2(way.to.x, way.to.z) - from;
            const float length = glm::length(whole);
            if (length < ShortestWay)
                continue;

            const glm::vec2 direction = whole / length;
            for (const auto [entity, plant, placement] :
                 registry.view<Plant, const World::Placement>(entt::exclude<World::Hidden>).each())
            {
                const PlantTraits& traits = GetPlantTraits(plant.kind);
                if (traits.size == PlantSize::BigTree || plant.isFelled || plant.shape.crush > MaxCrush)
                    continue;

                // Only in the tick in which the shell passes the middle.
                const glm::vec2 position(placement.position.x, placement.position.z);
                const float passing = glm::dot(position - from, direction);
                if (passing < 0.0f || passing >= length)
                    continue;

                const float scale = placement.scale.y;
                const float radius = traits.crownRadius * scale;
                const float height = glm::mix(way.from.y, way.to.y, passing / length);
                const float gap = glm::length(
                    glm::vec2(glm::distance(position, from + direction * passing), height - traits.crownHeight * scale));
                if (gap >= radius)
                    continue;

                const float depth = 1.0f - gap / radius;
                plant.leanSpeed += direction * (traits.size == PlantSize::Bush ? BushPush : TreePush);
                DropLeaves(traits, scale, position, height, static_cast<int>(std::ceil(LeafCount * std::sqrt(depth))),
                           direction * LeafSpeed, ground, random, debris);
            }
        }
    }

    void FadeCrowns(entt::registry& registry, const glm::vec3& cameraPosition, float seconds)
    {
        constexpr float TankHeight = 1.0f; // Of its middle, in meters
        constexpr float TankRadius = 1.6f;
        constexpr float SoftWidth = 1.4f; // The crown fades little by little while the tank drives this far under it
        constexpr float FadeTime = 0.25f; // In seconds

        // From the middle of a tank to the camera.
        struct Look
        {
            glm::vec3 middle{0.0f};
            glm::vec3 direction{0.0f}; // Length 1
        };

        std::vector<Look> looks;
        for (const auto [tank, placement, rig] : registry.view<const World::Placement, const TankRig>().each())
        {
            const glm::vec3 middle = placement.position + glm::vec3(0.0f, TankHeight, 0.0f);
            looks.push_back(Look{.middle = middle, .direction = glm::normalize(cameraPosition - middle)});
        }

        for (const auto [entity, plant, placement, transparency] :
             registry.view<Plant, const World::Placement, const World::Transparency>().each())
        {
            const PlantTraits& traits = GetPlantTraits(plant.kind);
            const glm::vec3 crown = placement.position + glm::vec3(0.0f, traits.crownHeight * placement.scale.y, 0.0f);

            float goal = 0.0f;
            const float reach = traits.crownRadius * placement.scale.x + TankRadius;
            for (const Look& look : looks)
            {
                // How far the crown is from the line between the tank and the camera.
                const glm::vec3 side = glm::cross(crown - look.middle, look.direction);
                const float squaredDistance = glm::dot(side, side);
                if (squaredDistance < reach * reach)
                    goal = std::max(goal, std::min((reach - std::sqrt(squaredDistance)) / SoftWidth, 1.0f));
            }

            const float step = seconds / FadeTime;
            plant.shape.fade += std::clamp(goal - plant.shape.fade, -step, step);
        }
    }

    void PosePlants(entt::registry& registry, float interpolationFactor)
    {
        constexpr float LowestOpacity = 0.5f;

        // The crown of a big tree turns around this point of the trunk, which stands still. In meters.
        constexpr glm::vec3 CrownPivot(0.0f, 1.5f, 0.0f);

        // Of a plant that is pressed flat. High enough to be seen above the grass around it.
        constexpr float FlatHeight = 0.45f;
        constexpr float FlatWidth = 1.2f;

        for (const auto [entity, plant, placement, appearance, pose] :
             registry.view<Plant, const World::Placement, World::Appearance, World::Pose>(entt::exclude<World::Hidden>).each())
        {
            // Almost all plants stand still.
            const bool isStill = plant.shape == plant.previousShape;
            if (isStill && plant.posedShape == plant.shape)
                continue;
            plant.posedShape = isStill ? std::optional(plant.shape) : std::nullopt;

            const glm::vec2 worldLean = glm::mix(plant.previousShape.lean + plant.previousShape.sway,
                                                 plant.shape.lean + plant.shape.sway, interpolationFactor);
            const float crush = glm::mix(plant.previousShape.crush, plant.shape.crush, interpolationFactor);
            const float sink = glm::mix(plant.previousShape.sink, plant.shape.sink, interpolationFactor);

            appearance.windShare = CalculateWindShare(plant, glm::length(worldLean), crush);

            const float fade = glm::mix(plant.previousShape.fade, plant.shape.fade, interpolationFactor);
            if (World::Transparency* transparency = registry.try_get<World::Transparency>(entity); transparency != nullptr)
                transparency->opacity = glm::mix(1.0f, LowestOpacity, fade);

            const float sine = std::sin(placement.heading);
            const float cosine = std::cos(placement.heading);
            const glm::mat4 lean =
                CreateLean(glm::vec2(worldLean.x * cosine - worldLean.y * sine, worldLean.x * sine + worldLean.y * cosine));

            // The nodes are the trunk and the crown; a bush has only a crown.
            const PlantSize size = GetPlantTraits(plant.kind).size;
            if (size == PlantSize::BigTree)
            {
                const glm::mat4 toPivot = glm::translate(glm::mat4(1.0f), -CrownPivot);
                pose.nodeTransforms = {glm::mat4(1.0f), glm::translate(glm::mat4(1.0f), CrownPivot) * lean * toPivot};
                continue;
            }

            const float width = glm::mix(1.0f, FlatWidth, crush);
            const glm::mat4 sunk = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -sink / placement.scale.y, 0.0f));
            const glm::mat4 pressed = glm::scale(sunk, glm::vec3(width, glm::mix(1.0f, FlatHeight, crush), width));
            pose.nodeTransforms.assign(size == PlantSize::Bush ? 1 : 2, pressed * lean);
        }
    }

    void ResetPlants(entt::registry& registry, Physics::PhysicsWorld& physics)
    {
        for (const auto [entity, plant] : registry.view<Plant>().each())
        {
            if (plant.isFelled)
                physics.SetObstacleActive(plant.obstacle.value(), true);
            plant = Plant{.kind = plant.kind, .obstacle = plant.obstacle};
            registry.remove<World::Hidden>(entity);
        }
    }
}
