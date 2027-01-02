#include "Gameplay/GameSounds.h"

#include "Gameplay/Breakables.h"
#include "Gameplay/Fires.h"
#include "Gameplay/PlantMotion.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Player.h"
#include "Gameplay/ShellImpact.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDamage.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankWreck.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace SmallCaliber::Gameplay
{
    using Audio::Sound;
    using Audio::SoundEvent;
    using Audio::SoundLoop;

    namespace
    {
        // The place of a tank for a sound. The one of a player is always next to the ear.
        std::optional<glm::vec3> FindTankPlace(const entt::registry& registry, entt::entity tank)
        {
            if (registry.all_of<Player>(tank))
                return std::nullopt;

            return registry.get<World::Placement>(tank).position;
        }

        // How strong the wind blows, from 0 to 1. Three waves that never meet in the same way again, so the ear finds no
        // repetition, although the sounds of the wind, the grass and the leaves do repeat.
        float CalculateGust(double time)
        {
            constexpr double Turn = glm::two_pi<double>();
            const double waves = 0.5 * std::sin(time * Turn / 17.0) + 0.3 * std::sin(time * Turn / 29.0 + 1.0) +
                                 0.2 * std::sin(time * Turn / 47.0 + 2.0);

            return static_cast<float>(0.5 + 0.5 * waves);
        }

        void AddPlantSounds(entt::registry& registry, std::vector<SoundEvent>& sounds)
        {
            constexpr float HeardCrush = 0.15f;
            constexpr float GroundAngle = glm::radians(72.0f); // The crown comes down before the trunk

            for (const auto [entity, sound, plant, placement] :
                 registry.view<PlantSound, const Plant, const World::Placement>(entt::exclude<World::Hidden>).each())
            {
                const bool isNowFelled = plant.isFelled && !sound.wasFelled;
                sound.wasFelled = plant.isFelled;
                if (isNowFelled)
                    sounds.push_back({.sound = Sound::TreeCrack, .place = placement.position});

                if (plant.isFelled && glm::length(plant.previousShape.lean) < GroundAngle &&
                    glm::length(plant.shape.lean) >= GroundAngle)
                    sounds.push_back({.sound = Sound::TreeFall, .place = placement.position});

                if (!plant.isFelled && plant.previousShape.crush < HeardCrush && plant.shape.crush >= HeardCrush)
                    sounds.push_back({.sound = Sound::Bush, .place = placement.position});
            }
        }
    }

    void AddHitSounds(const entt::registry& registry, const ShellHit& hit, const World::GroundMap& ground,
                      std::vector<SoundEvent>& sounds)
    {
        // The explosion is always there, but what was hit is more important.
        constexpr float QuietExplosion = 0.35f;
        constexpr float MuffledExplosion = 0.7f;

        const entt::entity target = FindSolid(registry, hit.body);
        if (target != entt::null && registry.any_of<TankDamage, TankWreck>(target))
        {
            const bool isPlayer = registry.all_of<Player>(target);
            sounds.push_back({.sound = isPlayer ? Sound::PlayerHit : Sound::ScoutHit,
                              .place = isPlayer ? std::nullopt : std::optional(hit.position)});
            sounds.push_back({.sound = Sound::Explosion, .place = hit.position, .volume = QuietExplosion});
            return;
        }

        const Material material = target != entt::null ? registry.get<Solid>(target).material
                                                       : FindGroundMaterial(ground, glm::vec2(hit.position.x, hit.position.z));
        switch (material)
        {
            case Material::Water:
                sounds.push_back({.sound = Sound::Splash, .place = hit.position});
                break;
            case Material::Stone:
                sounds.push_back({.sound = Sound::HitStone, .place = hit.position});
                sounds.push_back({.sound = Sound::Explosion, .place = hit.position, .volume = QuietExplosion});
                break;
            case Material::Wood:
            case Material::Metal:
            case Material::Cloth:
            case Material::Straw:
                sounds.push_back({.sound = Sound::Explosion, .place = hit.position, .volume = MuffledExplosion});
                break;
            default:
                sounds.push_back({.sound = Sound::Explosion, .place = hit.position});
                break;
        }
    }

    void AddBreakingSounds(entt::registry& registry, float seconds, std::vector<SoundEvent>& sounds)
    {
        constexpr float RestTime = 0.3f; // In seconds. The boards of a fence do not all fly away in the same tick

        for (const auto [entity, sound, thing, placement] :
             registry.view<BreakingSound, const Breakable, const World::Placement>().each())
        {
            const auto looseCount = static_cast<std::size_t>(std::ranges::count_if(thing.pieces, &Breakable::Piece::isLoose));
            sound.restTime = std::max(sound.restTime - seconds, 0.0f);
            if (looseCount > sound.looseCount && sound.restTime == 0.0f)
            {
                sounds.push_back({.sound = sound.sound, .place = placement.position});
                sound.restTime = RestTime;
            }
            sound.looseCount = looseCount;
        }

        AddPlantSounds(registry, sounds);
    }

    void AddTankLoops(const entt::registry& registry, const World::GroundMap& ground, float seconds,
                      std::vector<SoundLoop>& loops)
    {
        for (const auto [tank, drive, tracks, placement] :
             registry.view<const TankDrive, const TankTracks, const World::Placement>().each())
        {
            const TrackMovement movement = CalculateMovement(tracks, seconds);
            const float trackSpeed = std::max(std::abs(movement.speeds[LeftSide]), std::abs(movement.speeds[RightSide]));
            const float share = std::min(trackSpeed / drive.handling.maxSpeed, 1.0f);

            // An engine that has to bring the tank up to its speed turns faster.
            constexpr float FullSpeed = 0.9f;
            const bool isStarting = drive.moveDirection != glm::vec2(0.0f) && share < FullSpeed;

            const bool isPlayer = registry.all_of<Player>(tank);
            const std::uint32_t source = entt::to_integral(tank);
            const std::optional<glm::vec3> place = FindTankPlace(registry, tank);
            loops.push_back({.sound = isPlayer ? Sound::Engine : Sound::ScoutEngine,
                             .source = source,
                             .place = place,
                             .volume = 0.55f + 0.45f * share,
                             .pitch = 0.8f + 0.35f * share + (isStarting ? 0.06f : 0.0f)});
            if (isPlayer)
                loops.push_back({.sound = Sound::Tracks,
                                 .source = source,
                                 .place = place,
                                 .volume = std::min(share * 1.5f, 1.0f),
                                 .pitch = 0.65f + 0.4f * share});

            constexpr float HeardDepth = 0.05f; // In meters
            if (ground.ReadWaterDepth(glm::vec2(placement.position.x, placement.position.z)) > HeardDepth)
                loops.push_back({.sound = Sound::WaterDrive,
                                 .source = source,
                                 .place = place,
                                 .volume = std::min(share * 1.3f, 1.0f),
                                 .pitch = 0.8f + 0.25f * share});
        }

        for (const auto [wreck, state, placement, previous] :
             registry.view<const TankWreck, const World::Placement, const World::PreviousPlacement>().each())
        {
            constexpr float LoudSpeed = 2.5f; // In meters per second
            const float speed = glm::distance(placement.position, previous.position) / seconds;
            const float share = std::min(speed / LoudSpeed, 1.0f);
            loops.push_back({.sound = Sound::WreckPush,
                             .source = entt::to_integral(wreck),
                             .place = placement.position,
                             .volume = share,
                             .pitch = 0.85f + 0.2f * share});
        }

        for (const auto [tank, burning, placement] : registry.view<const Burning, const World::Placement>().each())
        {
            constexpr float LoudHeight = 1.0f; // In meters. A small flame is quieter
            float strength = 0.0f;
            for (const Fire& fire : burning.fires)
                strength =
                    std::max(strength, CalculateFireStrength(fire, fire.age) * std::min(fire.height / LoudHeight, 1.0f));
            loops.push_back(
                {.sound = Sound::Fire, .source = entt::to_integral(tank), .place = placement.position, .volume = strength});
        }
    }

    void AddLandscapeLoops(const entt::registry& registry, const World::GroundMap& ground, glm::vec2 listener, double time,
                           std::vector<SoundLoop>& loops)
    {
        // Between the points of a brook lie short pieces, so the nearest point is near enough.
        const std::vector<Renderer::WaterStream>& streams = ground.GetStreams();
        for (std::size_t index = 0; index < streams.size(); ++index)
        {
            const auto nearest =
                std::ranges::min_element(streams[index].points, {}, [listener](const Renderer::WaterPoint& point)
                                         { return glm::distance(point.place, listener); });
            if (nearest != streams[index].points.end())
                loops.push_back({.sound = Sound::Brook,
                                 .source = static_cast<std::uint32_t>(index),
                                 .place = glm::vec3(nearest->place.x, 0.0f, nearest->place.y)});
        }

        constexpr float ForestReach = 25.0f;   // In meters
        constexpr float DenseForest = 7.0f;    // The sum for the whole sound. A tree right here counts as 1
        constexpr float GrassInForest = 0.35f; // How much of the grass is left there
        float density = 0.0f;
        for (const auto [entity, plant, placement] : registry.view<const Plant, const World::Placement>().each())
            if (GetPlantTraits(plant.kind).size != PlantSize::Bush && !plant.isFelled)
            {
                const float distance = glm::distance(glm::vec2(placement.position.x, placement.position.z), listener);
                density += std::max(1.0f - distance / ForestReach, 0.0f);
            }
        const float forestShare = std::min(density / DenseForest, 1.0f);

        // How much is left while the air is calm.
        constexpr float CalmWind = 0.45f;
        constexpr float CalmGrass = 0.6f;
        constexpr float CalmLeaves = 0.7f;
        constexpr float WindInForest = 0.6f;
        const float gust = CalculateGust(time);
        loops.push_back(
            {.sound = Sound::Wind, .volume = glm::mix(CalmWind, 1.0f, gust) * glm::mix(1.0f, WindInForest, forestShare)});
        loops.push_back(
            {.sound = Sound::Grass, .volume = glm::mix(CalmGrass, 1.0f, gust) * glm::mix(1.0f, GrassInForest, forestShare)});
        loops.push_back({.sound = Sound::Leaves, .volume = glm::mix(CalmLeaves, 1.0f, gust) * forestShare});
    }

    void BirdSongs::Update(const entt::registry& registry, glm::vec2 listener, float seconds, std::vector<SoundEvent>& sounds)
    {
        m_silenceLeft -= seconds;
        if (m_silenceLeft > 0.0f)
            return;

        constexpr float ShortestSilence = 7.0f; // In seconds, with the song itself
        constexpr float LongestSilence = 20.0f;
        m_silenceLeft = m_random.Generate(ShortestSilence, LongestSilence);

        // Nearer ones have flown away from the tank.
        constexpr float NearestBird = 10.0f; // In meters
        constexpr float FarthestBird = 40.0f;
        std::vector<glm::vec3> trees;
        for (const auto [entity, plant, placement] : registry.view<const Plant, const World::Placement>().each())
        {
            const float distance = glm::distance(glm::vec2(placement.position.x, placement.position.z), listener);
            if (GetPlantTraits(plant.kind).size != PlantSize::Bush && !plant.isFelled && distance > NearestBird &&
                distance < FarthestBird)
                trees.push_back(placement.position);
        }
        if (trees.empty())
            return;

        const auto index = static_cast<std::size_t>(m_random.Generate(0.0f, static_cast<float>(trees.size())));
        sounds.push_back({.sound = Sound::Birds, .place = trees[std::min(index, trees.size() - 1)]});
    }
}
