#include "Gameplay/Breakables.h"
#include "Gameplay/GameSounds.h"
#include "Gameplay/PlantMotion.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDamage.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Physics/PhysicsWorld.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    using Audio::Sound;

    namespace
    {
        constexpr float TickTime = 1.0f / 60.0f;

        const World::GroundMap& GetGround()
        {
            static const World::GroundMap ground(glm::vec2(64.0f));
            return ground;
        }

        std::ptrdiff_t Count(const std::vector<Audio::SoundEvent>& sounds, Sound sound)
        {
            return std::ranges::count(sounds, sound, &Audio::SoundEvent::sound);
        }

        const Audio::SoundLoop* Find(const std::vector<Audio::SoundLoop>& loops, Sound sound)
        {
            const auto found = std::ranges::find(loops, sound, &Audio::SoundLoop::sound);

            return found != loops.end() ? &*found : nullptr;
        }

        // Drives at this speed straight ahead.
        entt::entity AddTank(entt::registry& registry, float speed)
        {
            const entt::entity tank = registry.create();
            registry.emplace<World::Placement>(tank, World::Placement{.position = glm::vec3(3.0f, 0.0f, 4.0f)});
            registry.emplace<TankDrive>(tank);
            registry.emplace<TankTracks>(tank, TankTracks{.distances = {speed * TickTime, speed * TickTime}});

            return tank;
        }
    }

    TEST(GameSoundsTests, ShellSoundsLikeWhatItHits)
    {
        entt::registry registry;
        Physics::PhysicsWorld physics;
        const auto hit = [&](Material material, bool isTank, bool isPlayer)
        {
            const Physics::BodyHandle body = physics.AddMovingBox(Physics::Box{.size = glm::vec2(2.0f)});
            const entt::entity target = registry.create();
            registry.emplace<Solid>(target, Solid{.material = material, .bodies = {body}});
            registry.emplace<Physics::BodyHandle>(target, body);
            if (isTank)
                registry.emplace<TankDamage>(target);
            if (isPlayer)
                registry.emplace<Player>(target);

            std::vector<Audio::SoundEvent> sounds;
            AddHitSounds(registry, ShellHit{.body = body}, GetGround(), sounds);

            return sounds;
        };

        EXPECT_EQ(hit(Material::Stone, false, false).front().sound, Sound::HitStone);
        EXPECT_EQ(hit(Material::Wood, false, false).front().sound, Sound::Explosion);

        const Audio::SoundEvent enemyHit = hit(Material::Metal, true, false).front();
        EXPECT_EQ(enemyHit.sound, Sound::ScoutHit);
        EXPECT_TRUE(enemyHit.place.has_value());

        const Audio::SoundEvent ownHit = hit(Material::Metal, true, true).front();
        EXPECT_EQ(ownHit.sound, Sound::PlayerHit);
        EXPECT_FALSE(ownHit.place.has_value());
    }

    TEST(GameSoundsTests, ThingIsHeardAgainOnlyWhenMoreOfItBreaks)
    {
        entt::registry registry;
        const entt::entity fence = registry.create();
        registry.emplace<World::Placement>(fence);
        registry.emplace<BreakingSound>(fence, BreakingSound{.sound = Sound::Fence});
        Breakable& thing = registry.emplace<Breakable>(fence);
        thing.pieces.resize(3);

        std::vector<Audio::SoundEvent> sounds;
        AddBreakingSounds(registry, TickTime, sounds);
        EXPECT_TRUE(sounds.empty());

        thing.pieces[0].isLoose = true;
        AddBreakingSounds(registry, TickTime, sounds);
        thing.pieces[1].isLoose = true; // At once after the first one: still the same crack
        for (int tick = 0; tick < 60; ++tick)
            AddBreakingSounds(registry, TickTime, sounds);
        EXPECT_EQ(Count(sounds, Sound::Fence), 1);

        thing.pieces[2].isLoose = true;
        AddBreakingSounds(registry, TickTime, sounds);
        EXPECT_EQ(Count(sounds, Sound::Fence), 2);
    }

    TEST(GameSoundsTests, TreeCracksAndThenFalls)
    {
        entt::registry registry;
        const entt::entity tree = registry.create();
        registry.emplace<World::Placement>(tree);
        registry.emplace<PlantSound>(tree);
        Plant& plant = registry.emplace<Plant>(tree);

        std::vector<Audio::SoundEvent> sounds;
        plant.isFelled = true;
        constexpr int TickCount = 90;
        for (int tick = 1; tick <= TickCount; ++tick)
        {
            plant.previousShape = plant.shape;
            plant.shape.lean.x = glm::radians(static_cast<float>(tick));
            AddBreakingSounds(registry, TickTime, sounds);
        }

        ASSERT_EQ(sounds.size(), 2u);
        EXPECT_EQ(sounds[0].sound, Sound::TreeCrack);
        EXPECT_EQ(sounds[1].sound, Sound::TreeFall);
    }

    TEST(GameSoundsTests, EngineOfDrivingTankIsLouderAndHigher)
    {
        entt::registry registry;
        registry.emplace<Player>(AddTank(registry, 0.0f));
        std::vector<Audio::SoundLoop> standing;
        AddTankLoops(registry, GetGround(), TickTime, standing);

        registry.clear();
        registry.emplace<Player>(AddTank(registry, 5.0f));
        std::vector<Audio::SoundLoop> driving;
        AddTankLoops(registry, GetGround(), TickTime, driving);

        ASSERT_NE(Find(standing, Sound::Engine), nullptr);
        ASSERT_NE(Find(driving, Sound::Engine), nullptr);
        EXPECT_FALSE(Find(driving, Sound::Engine)->place.has_value());
        EXPECT_GT(Find(driving, Sound::Engine)->volume, Find(standing, Sound::Engine)->volume);
        EXPECT_GT(Find(driving, Sound::Engine)->pitch, Find(standing, Sound::Engine)->pitch);
        EXPECT_FLOAT_EQ(Find(standing, Sound::Tracks)->volume, 0.0f);
        EXPECT_GT(Find(driving, Sound::Tracks)->volume, 0.0f);
    }

    TEST(GameSoundsTests, EnemyIsHeardWhereItIs)
    {
        entt::registry registry;
        AddTank(registry, 5.0f);

        std::vector<Audio::SoundLoop> loops;
        AddTankLoops(registry, GetGround(), TickTime, loops);

        ASSERT_NE(Find(loops, Sound::ScoutEngine), nullptr);
        EXPECT_EQ(Find(loops, Sound::ScoutEngine)->place, glm::vec3(3.0f, 0.0f, 4.0f));
        EXPECT_EQ(Find(loops, Sound::Engine), nullptr);
    }

    namespace
    {
        void AddForest(entt::registry& registry, float distance)
        {
            for (int number = 0; number < 30; ++number)
            {
                const entt::entity tree = registry.create();
                registry.emplace<Plant>(tree, Plant{.kind = PlantKind::Oak});
                registry.emplace<World::Placement>(
                    tree, World::Placement{.position = glm::vec3(static_cast<float>(number % 6), 0.0f, distance)});
            }
        }
    }

    TEST(GameSoundsTests, LeavesTakePlaceOfGrassBetweenTrees)
    {
        entt::registry registry;
        std::vector<Audio::SoundLoop> meadow;
        AddLandscapeLoops(registry, GetGround(), glm::vec2(0.0f), 0.0, meadow);

        AddForest(registry, 3.0f);
        std::vector<Audio::SoundLoop> forest;
        AddLandscapeLoops(registry, GetGround(), glm::vec2(0.0f), 0.0, forest);

        EXPECT_FLOAT_EQ(Find(meadow, Sound::Leaves)->volume, 0.0f);
        EXPECT_GT(Find(forest, Sound::Leaves)->volume, 0.5f);
        EXPECT_LT(Find(forest, Sound::Grass)->volume, Find(meadow, Sound::Grass)->volume * 0.5f);
        EXPECT_LT(Find(forest, Sound::Wind)->volume, Find(meadow, Sound::Wind)->volume);
        EXPECT_EQ(Find(meadow, Sound::Brook), nullptr); // This ground has none
    }

    TEST(GameSoundsTests, WindSwellsAndCalmsDown)
    {
        const entt::registry registry;
        float quietest = 1.0f;
        float loudest = 0.0f;
        for (int second = 0; second < 120; ++second)
        {
            std::vector<Audio::SoundLoop> loops;
            AddLandscapeLoops(registry, GetGround(), glm::vec2(0.0f), second, loops);
            quietest = std::min(quietest, Find(loops, Sound::Wind)->volume);
            loudest = std::max(loudest, Find(loops, Sound::Wind)->volume);
        }

        EXPECT_GT(quietest, 0.4f); // Never silent
        EXPECT_LE(loudest, 1.0f);
        EXPECT_GT(loudest, quietest * 1.5f);
    }

    TEST(GameSoundsTests, BirdsSingNowAndThenInTrees)
    {
        entt::registry registry;
        const auto listen = [&registry]
        {
            BirdSongs birds;
            std::vector<Audio::SoundEvent> sounds;
            for (int tick = 0; tick < 120 * 60; ++tick) // Two minutes
                birds.Update(registry, glm::vec2(0.0f), TickTime, sounds);

            return sounds;
        };
        EXPECT_TRUE(listen().empty()); // No trees, no birds

        AddForest(registry, 20.0f);
        const std::vector<Audio::SoundEvent> songs = listen();
        EXPECT_GE(songs.size(), 6u);
        EXPECT_LE(songs.size(), 18u);
        for (const Audio::SoundEvent& song : songs)
        {
            EXPECT_EQ(song.sound, Sound::Birds);
            ASSERT_TRUE(song.place.has_value());
            EXPECT_FLOAT_EQ(song.place->z, 20.0f);
        }
    }
}
