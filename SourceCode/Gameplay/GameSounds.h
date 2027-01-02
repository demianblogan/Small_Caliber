#pragma once

#include "Audio/Sound.h"
#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingShells.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // What the things of a level sound like. Nothing here changes the game: it only looks at what has happened in a tick.

    // A component of a Breakable that is heard when it falls apart.
    struct BreakingSound
    {
        Audio::Sound sound = Audio::Sound::Fence;
        std::size_t looseCount = 0; // Of its pieces, after the last tick
        float restTime = 0.0f;      // Until it may be heard again, in seconds
    };

    // A component of a Plant.
    struct PlantSound
    {
        bool wasFelled = false; // After the last tick
    };

    // A shell has exploded. Call it before the damage is done: a tank that is destroyed is not a tank any more.
    void AddHitSounds(const entt::registry& registry, const ShellHit& hit, const World::GroundMap& ground,
                      std::vector<Audio::SoundEvent>& sounds);

    // One tick, after everything has moved and the shells have exploded: fences and other things that break, trees that fall
    // and bushes under the tracks.
    void AddBreakingSounds(entt::registry& registry, float seconds, std::vector<Audio::SoundEvent>& sounds);

    // What goes on now: engines, tracks, water around the tanks, wrecks that are pushed and fires. The seconds are the length
    // of a tick.
    void AddTankLoops(const entt::registry& registry, const World::GroundMap& ground, float seconds,
                      std::vector<Audio::SoundLoop>& loops);

    // The landscape around the listener, X and Z: brooks are heard where they flow, and under trees the leaves take the place
    // of the grass. Wind, grass and leaves swell and calm down together. The time is the one of the level in seconds.
    void AddLandscapeLoops(const entt::registry& registry, const World::GroundMap& ground, glm::vec2 listener, double time,
                           std::vector<Audio::SoundLoop>& loops);

    // Birds in the trees around the player. One of them sings now and then, each time in another tree.
    class BirdSongs
    {
    public:
        // One tick. The listener is at X and Z.
        void Update(const entt::registry& registry, glm::vec2 listener, float seconds, std::vector<Audio::SoundEvent>& sounds);

    private:
        Core::RandomGenerator m_random;
        float m_silenceLeft = 4.0f; // In seconds
    };
}
