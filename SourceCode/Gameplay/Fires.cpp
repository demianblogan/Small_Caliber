#include "Gameplay/Fires.h"

#include "Gameplay/TankRig.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float TimeToGrow = 0.35f; // In seconds

        // Of the gas, in meters per second. The same number is in Flame.hlsli.
        constexpr float RisingSpeed = 3.1f;

        // The newest gas starts at the foot with its speed, the wind takes along what is above it.
        void MoveGas(Fire& fire, const glm::vec3& foot, double time, float seconds)
        {
            constexpr float AirResistance = 2.6f; // How fast the gas takes over the speed of the air, as an exponent
            constexpr float StartShare = 0.25f;   // Of the speed of the air

            const float taken = 1.0f - std::exp(-AirResistance * seconds);
            for (Fire::Gas& gas : fire.gas)
            {
                gas.velocity = glm::mix(gas.velocity, CalculateAirSpeed(gas.place, time), taken);
                gas.place += gas.velocity * seconds;
            }

            const glm::vec3 way = fire.gas.empty() ? glm::vec3(0.0f) : foot - fire.foot;
            const glm::vec2 place(foot.x, foot.z);
            fire.gas.push_back(Fire::Gas{
                .place = place,
                .velocity = glm::vec2(way.x, way.z) / seconds + CalculateAirSpeed(place, time) * StartShare,
            });
            fire.foot = foot;
            fire.tickLength = seconds;

            const auto needed =
                static_cast<std::size_t>(fire.height * Renderer::Flame::SpineReach / (RisingSpeed * seconds)) + 3;
            if (fire.gas.size() > needed)
                fire.gas.erase(fire.gas.begin(), fire.gas.end() - static_cast<std::ptrdiff_t>(needed));
        }

        glm::vec3 FindFirePlace(const entt::registry& registry, entt::entity tank, const Fire& fire, float interpolationFactor)
        {
            const TankRig& rig = registry.get<TankRig>(tank);
            const std::vector<glm::mat4>& pose = registry.get<World::Pose>(tank).nodeTransforms;

            return glm::vec3(World::CalculateTransform(registry, tank, interpolationFactor) *
                             CalculateNodeTransform(*rig.shape, pose, fire.node) * glm::vec4(fire.place, 1.0f));
        }

        // Black and thick above a flame. Later there are only thin gray clouds.
        void AddSmoke(Fire& fire, const glm::vec3& place, float strength, float seconds, Core::RandomGenerator& random,
                      PuffCloud& puffs)
        {
            constexpr float ThinCount = 1.6f; // In a second
            constexpr float ThickCount = 6.5f;

            const float smokeAge = fire.age - fire.strongTime - fire.weakTime;
            const float fading = 1.0f - glm::smoothstep(fire.smokeTime * 0.5f, fire.smokeTime, smokeAge);
            const float size = 0.55f + fire.radius * 1.2f;
            const int count = fire.smoke.Release(glm::mix(ThinCount, ThickCount, strength), seconds);
            for (int index = 0; index < count; ++index)
            {
                const float scale = size * random.Generate(0.8f, 1.25f);
                const glm::vec2 bend = CalculateSpine(fire, place, std::max(fire.height * strength, 0.3f), 1.0f)[5];
                const glm::vec3 offset(bend.x + random.Generate(-1.0f, 1.0f) * fire.radius * 0.6f,
                                       fire.height * 0.75f * strength,
                                       bend.y + random.Generate(-1.0f, 1.0f) * fire.radius * 0.6f);
                puffs.Add(FlyingPuff{
                    .position = place + offset,
                    .velocity =
                        glm::vec3(random.Generate(-0.25f, 0.45f), random.Generate(1.1f, 2.0f), random.Generate(-0.25f, 0.35f)),
                    .startRadius = 0.26f * scale,
                    .endRadius = glm::mix(0.85f, 1.35f, strength) * scale,
                    .lifeTime = glm::mix(1.9f, 2.7f, strength) * random.Generate(0.8f, 1.2f),
                    .color =
                        glm::mix(glm::vec3(0.150f, 0.145f, 0.140f), glm::vec3(0.030f, 0.028f, 0.027f), std::sqrt(strength)) *
                        random.Generate(0.85f, 1.15f),
                    .opacity = glm::mix(0.36f, 0.72f, strength) * fading,
                    .seed = random.Generate(0.0f, 1.0f),
                    .rise = 2.6f,
                });
            }
        }

        void AddEmbers(Fire& fire, const glm::vec3& place, float strength, float seconds, Core::RandomGenerator& random,
                       FlyingGlows& glows)
        {
            constexpr float Count = 7.0f; // In a second

            for (int count = fire.embers.Release(Count * strength * std::min(fire.height, 1.5f), seconds); count > 0; --count)
                glows.Add(FlyingGlow{
                    .kind = Renderer::Glow::Kind::Tail,
                    .position = place + glm::vec3(random.Generate(-0.7f, 0.7f) * fire.radius, fire.height * 0.4f * strength,
                                                  random.Generate(-0.7f, 0.7f) * fire.radius),
                    .velocity =
                        glm::vec3(random.Generate(-0.4f, 1.2f), random.Generate(1.6f, 3.4f), random.Generate(-0.5f, 0.8f)),
                    .startSize = 0.09f,
                    .endSize = 0.04f,
                    .widthShare = 0.35f,
                    .color = glm::vec3(6.0f, 2.1f, 0.35f),
                    .lifeTime = random.Generate(0.5f, 1.2f),
                    .airResistance = 0.6f,
                });
        }
    }

    glm::vec2 CalculateAirSpeed(glm::vec2 place, double time)
    {
        constexpr glm::vec2 Direction(0.92f, 0.39f); // The same as in Wind.cpp
        constexpr glm::vec2 Side(-0.39f, 0.92f);
        constexpr float MeanSpeed = 0.95f; // In meters per second

        // Gusts run with the wind over the level. Rhythms that do not fit together never repeat.
        const double along = glm::dot(place, Direction);
        const double across = glm::dot(place, Side);
        const auto wave = [&](double length, double period, double shift)
        {
            return static_cast<float>(
                std::sin((along / length - time / period) * std::numbers::pi * 2.0 + shift + across * 0.35));
        };
        const float gust = 0.38f * wave(31.0, 7.3, 0.0) + 0.24f * wave(13.0, 3.1, 1.7) + 0.16f * wave(5.0, 1.27, 4.1);
        const float aside = 0.30f * wave(9.0, 2.3, 2.9) + 0.28f * wave(3.5, 0.93, 0.6);

        return Direction * (MeanSpeed * (1.0f + gust)) + Side * (MeanSpeed * aside);
    }

    std::array<glm::vec2, Renderer::Flame::SpineCount> CalculateSpine(const Fire& fire, const glm::vec3& foot, float height,
                                                                      float interpolationFactor)
    {
        std::array<glm::vec2, Renderer::Flame::SpineCount> spine{};
        if (fire.gas.size() < 2)
            return spine;

        const glm::vec2 start(foot.x, foot.z);
        const float back = 1.0f - interpolationFactor; // In ticks
        const auto last = static_cast<float>(fire.gas.size() - 1);
        for (std::size_t index = 1; index < spine.size(); ++index)
        {
            const float way = static_cast<float>(index) / static_cast<float>(spine.size() - 1) * Renderer::Flame::SpineReach;
            const float ticks = way * height / (RisingSpeed * fire.tickLength);

            // In a young fire not even the oldest gas has come so far.
            const float number = std::min(ticks + back, last);
            const auto newer = std::min(static_cast<std::size_t>(number), fire.gas.size() - 2);
            const Fire::Gas& gas = fire.gas[fire.gas.size() - 1 - newer];
            const Fire::Gas& olderGas = fire.gas[fire.gas.size() - 2 - newer];
            const float share = number - static_cast<float>(newer);
            spine[index] = glm::mix(gas.place, olderGas.place, share) -
                           glm::mix(gas.velocity, olderGas.velocity, share) * (fire.tickLength * back) - start;
        }

        return spine;
    }

    float CalculateFireStrength(const Fire& fire, float age)
    {
        constexpr float WeakStrength = 0.5f;

        if (age <= 0.0f)
            return 0.0f;

        const float way = (age - fire.strongTime) / fire.weakTime; // From 0 to 1 while the fire is weak
        const float weakening = glm::mix(1.0f, WeakStrength, glm::smoothstep(0.0f, 0.25f, way));

        return std::min(age / TimeToGrow, 1.0f) * weakening * (1.0f - glm::smoothstep(0.5f, 1.0f, way));
    }

    void UpdateFires(entt::registry& registry, double time, float seconds, Core::RandomGenerator& random, PuffCloud& puffs,
                     FlyingGlows& glows)
    {
        for (const auto [tank, burning] : registry.view<Burning>().each())
        {
            for (Fire& fire : burning.fires)
            {
                if (fire.delay > 0.0f)
                {
                    fire.delay -= seconds;
                    continue;
                }

                fire.age += seconds;
                const float strength = CalculateFireStrength(fire, fire.age);
                const glm::vec3 place = FindFirePlace(registry, tank, fire, 1.0f);
                MoveGas(fire, place, time, seconds);
                AddSmoke(fire, place, strength, seconds, random, puffs);
                AddEmbers(fire, place, strength, seconds, random, glows);
            }
            std::erase_if(burning.fires,
                          [](const Fire& fire) { return fire.age > fire.strongTime + fire.weakTime + fire.smokeTime; });
        }
    }

    void CollectFires(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene)
    {
        scene.flames.clear();
        for (const auto [tank, burning] : registry.view<const Burning>().each())
            for (const Fire& fire : burning.fires)
                if (const float strength = CalculateFireStrength(fire, fire.age); strength > 0.0f)
                {
                    const glm::vec3 foot = FindFirePlace(registry, tank, fire, interpolationFactor);
                    const float height = fire.height * glm::mix(0.35f, 1.0f, strength);
                    scene.flames.push_back(Renderer::Flame{
                        .position = foot,
                        .height = height,
                        .radius = fire.radius * glm::mix(0.55f, 1.0f, strength),
                        .strength = strength,
                        .seed = fire.seed,
                        .spine = CalculateSpine(fire, foot, height, interpolationFactor),
                    });
                }

        const auto calculateDistance = [&](const Renderer::Flame& flame)
        { return glm::distance(flame.position, scene.camera.target); };
        std::ranges::sort(scene.flames, {}, calculateDistance);

        for (const Renderer::Flame& flame : scene.flames)
        {
            // No fire burns evenly. Two rhythms that do not fit together never repeat.
            const double time = scene.time + double{flame.seed} * 100.0;
            const auto flicker = static_cast<float>(1.0 + 0.16 * std::sin(time * 11.0) + 0.12 * std::sin(time * 17.3));
            const float brightness = 5.0f * flame.strength * flicker * std::min(flame.height, 2.0f);
            scene.lamps.push_back(Renderer::Lamp{
                .position = flame.position + glm::vec3(0.0f, 0.3f + flame.height * 0.45f, 0.0f),
                .color = brightness * glm::vec3(1.0f, 0.42f, 0.10f),
            });
        }
    }
}
