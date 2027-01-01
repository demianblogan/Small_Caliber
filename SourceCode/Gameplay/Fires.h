#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/Emitter.h"
#include "Gameplay/FlyingGlows.h"
#include "Gameplay/PuffCloud.h"
#include "Renderer/Flame.h"
#include "Renderer/Scene.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A place of a tank that burns. First the flame is strong, then weak, and in the end only smoke is left.
    struct Fire
    {
        std::size_t node = 0;    // Of the model: the fire moves with it
        glm::vec3 place{0.0f};   // Of its foot, in the space of the node
        float height = 1.0f;     // Of the strong flame, in meters
        float radius = 0.3f;     // In meters
        float strongTime = 1.0f; // All times are in seconds
        float weakTime = 1.0f;
        float smokeTime = 1.0f; // After the flame has gone out
        float delay = 0.0f;
        float seed = 0.0f; // See Renderer::Flame

        // A little of the burning gas. It gets its speed where it leaves the metal and flies on by itself: the wind only
        // slowly takes it along. So a gust bends the flame from below, and the bend rises with the gas.
        struct Gas
        {
            glm::vec2 place{0.0f};    // X and Z in the world
            glm::vec2 velocity{0.0f}; // In meters per second
        };

        std::vector<Gas> gas; // One for every tick, the newest one is the last

        float age = 0.0f;
        glm::vec3 foot{0.0f}; // In the world, after the last tick
        float tickLength = 0.0f;
        Emitter smoke;
        Emitter embers;
    };

    // A component of a tank with a World::Pose and a TankRig. Its fires are only seen: they hurt nobody, and neither grass nor
    // trees begin to burn.
    struct Burning
    {
        std::vector<Fire> fires;
    };

    // From 0, when there is no flame, to 1.
    [[nodiscard]] float CalculateFireStrength(const Fire& fire, float age);

    // The speed of the air at a place, X and Z, in meters per second. The time is the one of the level in seconds.
    [[nodiscard]] glm::vec2 CalculateAirSpeed(glm::vec2 place, double time);

    // Where the gas of the last ticks is now, seen from the foot of the fire, see Renderer::Flame.
    [[nodiscard]] std::array<glm::vec2, Renderer::Flame::SpineCount> CalculateSpine(const Fire& fire, const glm::vec3& foot,
                                                                                    float height, float interpolationFactor);

    // One tick: the fires grow older, their gas rises, and they give smoke and embers. Those that are over disappear.
    void UpdateFires(entt::registry& registry, double time, float seconds, Core::RandomGenerator& random, PuffCloud& puffs,
                     FlyingGlows& glows);

    // Replaces the flames of the scene and adds their light after the lamps that are there: the renderer shows only some of
    // them, so those next to the middle of the picture come first. Everything must be posed before.
    void CollectFires(const entt::registry& registry, float interpolationFactor, Renderer::Scene& scene);
}
