#include "Gameplay/GameSession.h"

#include "Core/Profiling/Profiler.h"
#include "Gameplay/AimMarks.h"
#include "Gameplay/Breakables.h"
#include "Gameplay/DrivingObstacle.h"
#include "Gameplay/Enemy.h"
#include "Gameplay/EnemyChase.h"
#include "Gameplay/EnemyGunnery.h"
#include "Gameplay/EnemyOrders.h"
#include "Gameplay/EnemyPost.h"
#include "Gameplay/EnemySenses.h"
#include "Gameplay/ExhaustSmoke.h"
#include "Gameplay/Fires.h"
#include "Gameplay/GameSounds.h"
#include "Gameplay/HeavyScene.h"
#include "Gameplay/HullSway.h"
#include "Gameplay/LooseParts.h"
#include "Gameplay/ModelLoading.h"
#include "Gameplay/MuzzleBlast.h"
#include "Gameplay/PlantMotion.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Player.h"
#include "Gameplay/Props.h"
#include "Gameplay/ShellImpact.h"
#include "Gameplay/Solid.h"
#include "Gameplay/StartPlace.h"
#include "Gameplay/TankDamage.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankStance.h"
#include "Gameplay/TankTraffic.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TankWreck.h"
#include "Gameplay/TargetLock.h"
#include "Gameplay/TrackEffects.h"
#include "Gameplay/TrackPrints.h"
#include "Gameplay/WaterEffects.h"
#include "Gameplay/WayDriving.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        TargetBox FindTargetBox(const entt::registry& registry, entt::entity tank, const TankRig& rig,
                                float interpolationFactor)
        {
            constexpr float TurretHeight = 0.4f; // In meters, above the barrel

            const World::Placement placement = World::InterpolatePlacement(registry, tank, interpolationFactor);

            return TargetBox{.position = placement.position,
                             .heading = placement.heading,
                             .size = glm::vec3(rig.hullSize.x, rig.muzzleHeight + TurretHeight, rig.hullSize.y)};
        }

        constexpr glm::vec3 PlayerColor(0.005f, 0.250f, 1.000f); // In linear numbers

        // For the tanks that nobody plays.
        constexpr glm::vec3 OtherColor(0.850f, 0.030f, 0.015f);

        StartPlace CreateStartPlace(glm::vec2 place, float headingInDegrees)
        {
            return StartPlace{.position = glm::vec3(place.x, 0.0f, place.y), .heading = glm::radians(headingInDegrees)};
        }

        entt::entity CreateTank(entt::registry& registry, Physics::PhysicsWorld& physics, Renderer::ModelHandle model,
                                const TankRig& rig, const glm::vec3& color, const StartPlace& start)
        {
            const entt::entity tank = registry.create();
            registry.emplace<StartPlace>(tank, start);
            registry.emplace<World::Placement>(tank, World::Placement{.position = start.position, .heading = start.heading});
            registry.emplace<World::PreviousPlacement>(
                tank, World::PreviousPlacement{.position = start.position, .heading = start.heading});
            registry.emplace<World::Appearance>(tank, World::Appearance{.model = model, .paintColor = color});
            registry.emplace<World::Pose>(tank);
            const Physics::BodyHandle body =
                physics.AddMovingBox(Physics::Box{.position = start.position, .size = rig.hullSize, .heading = start.heading});
            registry.emplace<Physics::BodyHandle>(tank, body);
            registry.emplace<Solid>(tank, Solid{.material = Material::Metal, .bodies = {body}});
            registry.emplace<TankRig>(tank, rig);
            registry.emplace<TankTracks>(tank);
            registry.emplace<TankDrive>(tank);
            registry.emplace<TankGun>(tank);
            registry.emplace<TrackEffects>(tank);
            registry.emplace<WaterEffects>(tank);
            registry.emplace<ExhaustSmoke>(tank);
            registry.emplace<HullSway>(tank);
            registry.emplace<World::Stance>(tank);
            registry.emplace<TankTurret>(tank, TankTurret{.heading = start.heading, .previousHeading = start.heading});

            return tank;
        }

        // One of the level, which the editor can find.
        entt::entity AddTank(entt::registry& registry, Physics::PhysicsWorld& physics, Renderer::ModelHandle model,
                             const TankRig& rig, const LevelItem& item, const glm::vec3& color, const StartPlace& start)
        {
            constexpr float Height = 1.6f; // Of the turret, only for the mouse of the editor

            const entt::entity tank = CreateTank(registry, physics, model, rig, color, start);
            const glm::vec2 halfSize = rig.hullSize * 0.5f;
            registry.emplace<ItemPart>(tank, ItemPart{.item = item,
                                                      .bounds = {.lowest = glm::vec3(-halfSize.x, 0.0f, -halfSize.y),
                                                                 .highest = glm::vec3(halfSize.x, Height, halfSize.y)},
                                                      .start = World::Placement(registry.get<World::Placement>(tank))});

            return tank;
        }

        void AddCirclingTanks(entt::registry& registry, Physics::PhysicsWorld& physics, Renderer::ModelHandle model,
                              const TankRig& rig)
        {
            float startAngle = 0.0f;
            for (const StartPlace& start : CreateHeavySceneTanks())
            {
                const entt::entity tank = CreateTank(registry, physics, model, rig, OtherColor, start);
                registry.emplace<CirclingTank>(tank, CirclingTank{.startAngle = startAngle});
                startAngle += 1.0f;
            }
        }

        // All tanks, whole ones and destroyed ones.
        void PoseAllTanks(entt::registry& registry, float interpolationFactor)
        {
            PoseTanks(registry, interpolationFactor);
            PoseWrecks(registry, interpolationFactor);
            PoseDamage(registry);
            PoseLooseParts(registry, interpolationFactor);
        }

        BarrelView FindBarrel(const entt::registry& registry, entt::entity tank, float interpolationFactor)
        {
            const TankRig& rig = registry.get<TankRig>(tank);
            const glm::vec3 position = World::InterpolatePlacement(registry, tank, interpolationFactor).position;
            const World::Lean lean = World::InterpolateLean(registry, tank, interpolationFactor);

            return BarrelView{
                .position = position + glm::vec3(0.0f, rig.muzzleHeight + lean.height, 0.0f),
                .heading = InterpolateHeading(registry.get<TankTurret>(tank), interpolationFactor),
                .muzzleDistance = rig.muzzleDistance,
            };
        }
    }

    std::expected<GameSession::TankModel, std::string> GameSession::LoadTank(Renderer::RenderSystem& renderSystem,
                                                                             std::string_view name, const glm::vec3& exhaust)
    {
        std::expected<Renderer::ModelData, std::string> data =
            Renderer::LoadModel(Platform::GetExecutableDirectory() / "Assets" / "Models" / std::format("{}.glb", name));
        if (!data.has_value())
            return std::unexpected(data.error());

        std::expected<TankRig, std::string> rig = CreateTankRig(*data);
        if (!rig.has_value())
            return std::unexpected(std::format("{}: {}", name, rig.error()));
        rig->exhaust = exhaust;

        const std::expected<Renderer::ModelHandle, std::string> handle = renderSystem.AddModel(std::move(*data), name);
        if (!handle.has_value())
            return std::unexpected(handle.error());

        return TankModel{.handle = *handle, .rig = std::move(*rig)};
    }

    std::expected<GameSession, std::string> GameSession::Create(Renderer::RenderSystem& renderSystem, const Level& level,
                                                                float aspectRatio, bool areTanksCircling)
    {
        // As in Tools/Blender/MakePlayerTank.py and MakeEnemyTanks.py. The enemies are in the order of EnemyKind.
        constexpr glm::vec3 PlayerExhaust(-0.55f, 1.12f, 2.10f);
        constexpr std::array<glm::vec3, EnemyNames.size()> EnemyExhausts{glm::vec3(-1.02f, 1.18f, 1.82f),
                                                                         glm::vec3(-1.09f, 1.19f, 2.13f)};

        std::expected<TankModel, std::string> player = LoadTank(renderSystem, "PlayerTank", PlayerExhaust);
        if (!player.has_value())
            return std::unexpected(player.error());

        constexpr std::array<std::string_view, 1> ShellName{"Shell"};
        const auto shell = LoadModels(renderSystem, ShellName);
        if (!shell.has_value())
            return std::unexpected(shell.error());

        Models models{.level = {}, .player = std::move(*player), .enemies = {}, .shell = shell->front()};
        for (std::size_t kind = 0; kind < EnemyNames.size(); ++kind)
        {
            std::expected<TankModel, std::string> enemy = LoadTank(renderSystem, EnemyNames[kind], EnemyExhausts[kind]);
            if (!enemy.has_value())
                return std::unexpected(enemy.error());

            models.enemies[kind] = std::move(*enemy);
        }

        std::expected<Content, std::string> content = CreateContent(renderSystem, level, models, nullptr);
        if (!content.has_value())
            return std::unexpected(content.error());

        if (areTanksCircling)
            AddCirclingTanks(content->registry, content->physics, models.player.handle, models.player.rig);

        return GameSession(std::move(models), std::move(*content), level, aspectRatio);
    }

    std::expected<GameSession::Content, std::string> GameSession::CreateContent(Renderer::RenderSystem& renderSystem,
                                                                                const Level& level, Models& models,
                                                                                const World::GroundMap* shownGround)
    {
        entt::registry registry;
        Physics::PhysicsWorld physics;
        std::expected<World::GroundMap, std::string> ground =
            BuildLevel(level, registry, physics, renderSystem, models.level, shownGround);
        if (!ground.has_value())
            return std::unexpected(ground.error());

        AddPlayer(registry, physics, models.player, CreateStartPlace(level.playerPlace, level.playerHeadingInDegrees));
        AddEnemies(registry, physics, models.enemies, level.enemies);

        std::vector<glm::vec2> border;
        for (const BorderCorner& corner : level.border)
            border.push_back(corner.place);
        DrivingMap drivingMap(border, ground->CreateDeepWaterOutlines());
        drivingMap.AddShallowWater(*ground);
        UpdateDrivingMap(registry, drivingMap);

        return Content{.registry = std::move(registry),
                       .physics = std::move(physics),
                       .ground = std::move(*ground),
                       .drivingMap = std::move(drivingMap)};
    }

    void GameSession::AddPlayer(entt::registry& registry, Physics::PhysicsWorld& physics, const TankModel& model,
                                const StartPlace& start)
    {
        const entt::entity player =
            AddTank(registry, physics, model.handle, model.rig, LevelItem{LevelItem::Kind::Player}, PlayerColor, start);
        registry.emplace<Player>(player, Player{.number = 0});
        registry.emplace<TankDamage>(player, CreatePlayerDamage());
    }

    void GameSession::AddEnemies(entt::registry& registry, Physics::PhysicsWorld& physics, std::span<const TankModel> models,
                                 std::span<const EnemyPlace> places)
    {
        for (std::size_t index = 0; index < places.size(); ++index)
        {
            const EnemyPlace& place = places[index];
            const TankModel& model = models[std::to_underlying(place.kind)];
            const entt::entity enemy =
                AddTank(registry, physics, model.handle, model.rig, LevelItem{LevelItem::Kind::Enemy, index}, OtherColor,
                        CreateStartPlace(place.place, place.headingInDegrees));
            registry.emplace<Enemy>(enemy, Enemy{.kind = place.kind, .ownRanges = place.ownRanges, .id = place.id});
            registry.emplace<TankDamage>(enemy, CreateTankDamage(place.kind));
            registry.emplace<LookingAround>(enemy);
            registry.emplace<EnemySenses>(enemy);
            registry.emplace<EnemyGunner>(enemy);
            EnemyPost& post = registry.emplace<EnemyPost>(enemy, EnemyPost{.line = CollectPost(place),
                                                                           .isPursuitEndless = place.isPursuitEndless,
                                                                           .isHolding = place.order == EnemyOrder::Hold});
            if (!NeedsRoute(place.order))
                post.heading = registry.get<World::Placement>(enemy).heading;
            else
                registry.emplace<RouteDriving>(enemy, CreateRouteDriving(place));
        }
    }

    GameSession::GameSession(Models models, Content content, const Level& level, float aspectRatio)
        : m_models(std::move(models))
        , m_registry(std::move(content.registry))
        , m_physics(std::move(content.physics))
        , m_ground(std::move(content.ground))
        , m_drivingMap(std::move(content.drivingMap))
        , m_light(level.light)
        , m_border(level.border)
        , m_playerStart(CreateStartPlace(level.playerPlace, level.playerHeadingInDegrees))
        , m_enemies(level.enemies)
        , m_texts(level.texts)
        , m_missions(CollectFinishedMissions(level))
        , m_missionStates(StartMissions(m_missions, m_enemies, m_texts))
        , m_missionSigns(m_missions, m_registry, m_ground)
        , m_starSeconds(level.starSeconds)
        , m_counts{.enemies = static_cast<int>(level.enemies.size())}
        , m_senseConditions(level.senseConditions)
        , m_levelSize(CalculateLevelSize(level))
        , m_camera(World::ViewSettings{}, m_levelSize)
    {
        m_camera.Reset(FindMiddleOfPlayers(m_registry), aspectRatio);
    }

    std::expected<void, std::string> GameSession::Rebuild(Renderer::RenderSystem& renderSystem, const Level& level,
                                                          float aspectRatio)
    {
        std::expected<Content, std::string> content = CreateContent(renderSystem, level, m_models, &m_ground);
        if (!content.has_value())
            return std::unexpected(content.error());

        // The wind and the clouds go on from where they are.
        const double previousTime = m_previousTime;
        const double time = m_time;
        const std::uint32_t buildNumber = m_buildNumber + 1;
        *this = GameSession(std::move(m_models), std::move(*content), level, aspectRatio);
        m_previousTime = previousTime;
        m_time = time;
        m_buildNumber = buildNumber;

        return {};
    }

    std::expected<void, std::string> GameSession::LoadAllModels(Renderer::RenderSystem& renderSystem)
    {
        return Gameplay::LoadAllModels(renderSystem, m_models.level);
    }

    Renderer::Bounds GameSession::AddPreview(const Level& things, const World::GroundMap& ground, Renderer::Scene& scene) const
    {
        constexpr std::uint32_t FirstId = 0xF0000000; // No entity has such a number
        constexpr float TankHeight = 2.2f;

        assert(m_models.level.block.has_value() && m_models.level.plants.has_value() && m_models.level.props.has_value());

        Renderer::Bounds all{.lowest = glm::vec3(std::numeric_limits<float>::max()),
                             .highest = glm::vec3(std::numeric_limits<float>::lowest())};
        std::uint32_t id = FirstId;
        const auto add = [&](Renderer::ModelHandle model, const glm::vec3& position, float headingInDegrees,
                             const glm::vec3& scale, const glm::vec3& color, const Renderer::Bounds& bounds)
        {
            const glm::mat4 turned = glm::rotate(glm::translate(glm::mat4(1.0f), position), glm::radians(headingInDegrees),
                                                 glm::vec3(0.0f, 1.0f, 0.0f));
            const glm::mat4 transform = glm::scale(turned, scale);
            scene.objects.push_back(
                Renderer::SceneObject{.model = model, .id = id++, .transform = transform, .paintColor = color});
            for (const float x : {bounds.lowest.x, bounds.highest.x})
                for (const float y : {bounds.lowest.y, bounds.highest.y})
                    for (const float z : {bounds.lowest.z, bounds.highest.z})
                    {
                        const auto corner = glm::vec3(transform * glm::vec4(x, y, z, 1.0f));
                        all.lowest = glm::min(all.lowest, corner);
                        all.highest = glm::max(all.highest, corner);
                    }
        };

        for (const PlantPlace& plant : things.plants)
        {
            constexpr float Roundness = 0.75f; // A round crown does not reach the corners of a box

            const PlantTraits& traits = GetPlantTraits(plant.kind);
            const float reach = traits.crownRadius * Roundness;
            add((*m_models.level.plants)[std::to_underlying(plant.kind)], glm::vec3(plant.x, 0.0f, plant.z),
                plant.headingInDegrees, glm::vec3(plant.scale), glm::vec3(1.0f),
                Renderer::Bounds{.lowest = glm::vec3(-reach, 0.0f, -reach),
                                 .highest = glm::vec3(reach, traits.height, reach)});
        }

        std::vector<PropPlace> props = things.props;
        for (const FenceRow& fence : things.fences)
            AddFence(fence, props);
        for (const PropPlace& prop : props)
        {
            const std::size_t kind = std::to_underlying(prop.kind);
            const float height = prop.kind == PropKind::WoodenBridge ? 0.0f : ground.ReadHeight(glm::vec2(prop.x, prop.z));
            add(m_models.level.props->handles[kind], glm::vec3(prop.x, height, prop.z), prop.headingInDegrees,
                glm::vec3(prop.scale), glm::vec3(1.0f), m_models.level.props->bounds[kind]);
        }

        for (const EnemyPlace& enemy : things.enemies)
        {
            const TankModel& model = m_models.enemies[std::to_underlying(enemy.kind)];
            const glm::vec2 halfSize = model.rig.hullSize * 0.5f;
            add(model.handle, glm::vec3(enemy.place.x, 0.0f, enemy.place.y), enemy.headingInDegrees, glm::vec3(1.0f),
                OtherColor,
                Renderer::Bounds{.lowest = glm::vec3(-halfSize.x, 0.0f, -model.rig.muzzleDistance),
                                 .highest = glm::vec3(halfSize.x, TankHeight, halfSize.y)});
        }

        for (const Block& block : things.blocks)
            add(*m_models.level.block, glm::vec3(block.x, block.size.y * 0.5f, block.z), block.headingInDegrees, block.size,
                block.color, Renderer::Bounds{.lowest = glm::vec3(-0.5f), .highest = glm::vec3(0.5f)});

        return all;
    }

    std::expected<void, std::string> GameSession::RepaintGround(Renderer::RenderSystem& renderSystem, const Level& level,
                                                                const Renderer::ImageData* paint, glm::vec2 lowest,
                                                                glm::vec2 highest)
    {
        return Gameplay::RepaintGround(level, paint, lowest, highest, m_ground, renderSystem);
    }

    const World::GroundMap& GameSession::GetGround() const noexcept
    {
        return m_ground;
    }

    void GameSession::Restart(float aspectRatio)
    {
        // Some of the tanks may be wrecks, so all of them are made anew.
        RemoveWrecks(m_registry, m_physics, m_drivingMap);
        for (const auto [tank, damage, body] : m_registry.view<const TankDamage, const Physics::BodyHandle>().each())
            m_physics.Remove(body);
        const auto tanks = m_registry.view<TankDamage>();
        m_registry.destroy(tanks.begin(), tanks.end());
        AddPlayer(m_registry, m_physics, m_models.player, m_playerStart);
        AddEnemies(m_registry, m_physics, m_models.enemies, m_enemies);
        SetBalance(m_balance);
        m_missionStates = StartMissions(m_missions, m_enemies, m_texts);
        m_lastWreckKind.reset();
        m_counts = BattleCounts{.enemies = static_cast<int>(m_enemies.size())};
        m_result.reset();

        // The tanks that cannot be destroyed are still the old ones, see HeavyScene.h.
        for (const auto& [tank, start, body, tracks, drive] :
             m_registry.view<const StartPlace, const Physics::BodyHandle, TankTracks, TankDrive>().each())
        {
            m_physics.SetPlace(body, start.position, start.heading);
            m_registry.replace<World::Placement>(tank, World::Placement{.position = start.position, .heading = start.heading});
            m_registry.replace<World::PreviousPlacement>(
                tank, World::PreviousPlacement{.position = start.position, .heading = start.heading});
            m_registry.replace<TankTurret>(tank, TankTurret{.heading = start.heading, .previousHeading = start.heading});
            drive = TankDrive{.handling = drive.handling};
            tracks = TankTracks{.distanceFromMiddle = tracks.distanceFromMiddle};
            m_registry.replace<TankGun>(tank);
            m_registry.replace<TrackEffects>(tank);
            m_registry.replace<WaterEffects>(tank);
            m_registry.replace<ExhaustSmoke>(tank);
            m_registry.replace<HullSway>(tank);
            m_registry.replace<World::Stance>(tank);
        }

        ResetPlants(m_registry, m_physics);
        ResetBreakables(m_registry, m_physics);
        m_missionSigns.Reset(m_registry, m_physics);
        UpdateDrivingMap(m_registry, m_drivingMap);
        m_previousTime = 0.0;
        m_time = 0.0;
        m_newTrackPrints.clear();
        m_areTracksErased = true;
        m_newSounds.clear();
        m_shells.Clear();
        m_glows.Clear();
        m_shockWaves.Clear();
        m_waterMotion.Clear();
        m_hitShock.Clear();
        m_hitSigns.Clear();
        m_puffs.Clear();
        m_debris.Clear();
        m_surfaceMarks.Clear();
        m_camera.Reset(FindMiddleOfPlayers(m_registry), aspectRatio);
    }

    void GameSession::SetBalance(const TankBalance& balance)
    {
        SetPlayerHandling(m_registry, balance.player);
        SetEnemyHandling(m_registry, balance.enemies);
        SetEnemyRanges(m_registry, balance.enemyRanges, m_senseConditions);
        m_balance = balance;
    }

    void GameSession::SetAimSize(float size) noexcept
    {
        m_aimSize = size;
    }

    void GameSession::SetAimAssist(bool isOn)
    {
        Gameplay::SetAimAssist(m_registry, isOn);
    }

    void GameSession::SetCameraShake(bool isOn) noexcept
    {
        m_isCameraShakeOn = isOn;
    }

    void GameSession::SetCameraFollowingAim(bool isFollowing) noexcept
    {
        m_isCameraFollowingAim = isFollowing;
    }

    void GameSession::SetTapeVisibility(TapeVisibility visibility) noexcept
    {
        m_tapeVisibility = visibility;
    }

    const Renderer::SceneLight& GameSession::GetLevelLight() const noexcept
    {
        return m_light;
    }

    World::LevelSize GameSession::GetLevelSize() const noexcept
    {
        return m_levelSize;
    }

    std::uint32_t GameSession::GetBuildNumber() const noexcept
    {
        return m_buildNumber;
    }

    const DrivingMap& GameSession::GetDrivingMap() const noexcept
    {
        return m_drivingMap;
    }

    glm::vec2 GameSession::GetPlayerPlace() const
    {
        const glm::vec3 middle = FindPlayers();

        return glm::vec2(middle.x, middle.z);
    }

    glm::vec3 GameSession::FindPlayers() const
    {
        return m_registry.view<const Player>().empty() ? m_lastPlayerPlace : FindMiddleOfPlayers(m_registry);
    }

    std::vector<Audio::SoundEvent> GameSession::TakeSounds()
    {
        return std::exchange(m_newSounds, {});
    }

    std::vector<Audio::SoundLoop> GameSession::FindSoundLoops() const
    {
        std::vector<Audio::SoundLoop> loops;
        AddTankLoops(m_registry, m_ground, m_tickLength, loops);
        AddLandscapeLoops(m_registry, m_ground, GetPlayerPlace(), m_time, loops);

        return loops;
    }

    float GameSession::GetPlayerHealth() const
    {
        for (const auto [tank, player, damage] : m_registry.view<const Player, const TankDamage>().each())
            if (player.number == 0)
                return damage.health;

        return 0.0f;
    }

    std::span<const MissionState> GameSession::GetMissions() const noexcept
    {
        return m_missionStates;
    }

    const std::optional<LevelResult>& GameSession::GetResult() const noexcept
    {
        return m_result;
    }

    std::vector<GameSession::HurtEnemy> GameSession::FindHurtEnemies(const Renderer::Camera& camera,
                                                                     float interpolationFactor) const
    {
        std::vector<HurtEnemy> enemies;
        for (const auto [tank, enemy, damage, rig] : m_registry.view<const Enemy, const TankDamage, const TankRig>().each())
            if (const float fullHealth = GetFullHealth(enemy.kind); damage.health < fullHealth)
                enemies.push_back(
                    HurtEnemy{.id = entt::to_integral(tank),
                              .place = FindFrameTop(FindTargetBox(m_registry, tank, rig, interpolationFactor), camera),
                              .health = damage.health,
                              .fullHealth = fullHealth});

        return enemies;
    }

    std::span<const HitSign> GameSession::GetHitSigns() const noexcept
    {
        return m_hitSigns.GetAll();
    }

    double GameSession::GetTime(float interpolationFactor) const noexcept
    {
        return glm::mix(m_previousTime, m_time, double{interpolationFactor});
    }

    void GameSession::SetPlayerInvulnerable(bool isInvulnerable) noexcept
    {
        m_isPlayerInvulnerable = isInvulnerable;
    }

    std::vector<GameSession::EnemyDriving> GameSession::GetEnemyDriving() const
    {
        std::vector<EnemyDriving> enemies;
        for (const auto [tank, enemy, placement] : m_registry.view<const Enemy, const World::Placement>().each())
        {
            EnemyDriving& result = enemies.emplace_back();
            result.place = glm::vec2(placement.position.x, placement.position.z);
            if (const WayDriving* driving = m_registry.try_get<const WayDriving>(tank); driving != nullptr)
            {
                result.way = CollectRest(driving->way, driving->passedLength);
                result.way.insert(result.way.begin(), result.place);
                result.isGoalReachable = driving->isSearchNeeded || driving->way.isComplete;
            }
        }

        return enemies;
    }

    std::vector<GameSession::HullShape> GameSession::GetHullShapes(float interpolationFactor) const
    {
        std::vector<HullShape> shapes;
        for (const auto [tank, rig] : m_registry.view<const TankRig>().each())
        {
            const World::Placement placement = World::InterpolatePlacement(m_registry, tank, interpolationFactor);
            shapes.push_back(HullShape{.place = glm::vec2(placement.position.x, placement.position.z),
                                       .heading = placement.heading,
                                       .size = rig.hullSize,
                                       .isPlayer = m_registry.all_of<Player>(tank),
                                       .isWreck = m_registry.all_of<TankWreck>(tank)});
        }

        return shapes;
    }

    std::vector<GameSession::EnemySensing> GameSession::GetEnemySensing() const
    {
        std::vector<EnemySensing> enemies;
        for (const auto [tank, senses, placement, turret] :
             m_registry.view<const EnemySenses, const World::Placement, const TankTurret>().each())
            enemies.push_back(EnemySensing{.place = glm::vec2(placement.position.x, placement.position.z),
                                           .heading = turret.heading,
                                           .ranges = senses.ranges,
                                           .isPlayerNoticed = senses.isPlayerNoticed,
                                           .isSuspicious = senses.suspiciousPlace.has_value()});

        return enemies;
    }

    const std::array<EnemyRanges, EnemyNames.size()>& GameSession::GetUsualRanges() const noexcept
    {
        return m_balance.enemyRanges;
    }

    void GameSession::SendEnemy(std::size_t number, glm::vec2 goal)
    {
        std::size_t passed = 0;
        for (const auto [tank, enemy, placement] : m_registry.view<const Enemy, const World::Placement>().each())
            if (passed++ == number)
            {
                m_registry.emplace_or_replace<WayDriving>(tank, WayDriving{.goal = goal});
                if (RouteDriving* route = m_registry.try_get<RouteDriving>(tank); route != nullptr)
                    route->isFinished = true;
                return;
            }
    }

    Renderer::Camera GameSession::GetCamera(float aspectRatio) const
    {
        return m_camera.GetCamera(aspectRatio, 1.0f);
    }

    std::optional<LevelItem> GameSession::FindItemOnRay(const glm::vec3& origin, const glm::vec3& direction) const
    {
        return Gameplay::FindItemOnRay(m_registry, origin, direction);
    }

    std::vector<std::array<glm::vec3, 4>> GameSession::FindItemOutlines(const LevelItem& item) const
    {
        return Gameplay::FindItemOutlines(m_registry, item);
    }

    void GameSession::ShowItemAt(const LevelItem& item, const ItemPlace& builtPlace, const ItemPlace& shownPlace)
    {
        Gameplay::ShowItemAt(m_registry, item, builtPlace, shownPlace);
    }

    void GameSession::SetControls(const Input::TankControls& controls)
    {
        ApplyControls(m_registry, 0, controls);
    }

    void GameSession::ZoomCamera(float notches) noexcept
    {
        m_camera.Zoom(notches);
    }

    void GameSession::ToggleCameraZoom() noexcept
    {
        m_camera.ToggleZoom();
    }

    void GameSession::FixedUpdate(float aspectRatio, float seconds)
    {
        PROFILE_ZONE("Tick");

        m_tickLength = seconds;
        m_previousTime = m_time;
        m_time += double{seconds};

        World::RememberPlacements(m_registry);
        SteerCirclingTanks(m_registry, m_time);
        ChasePlayers(m_registry, m_physics, m_drivingMap, seconds);
        FollowRoutes(m_registry, seconds);
        SteerAlongWays(m_registry, m_drivingMap, m_ground.GetBridges(), seconds);
        DriveTanks(m_registry, m_physics, seconds);
        m_physics.Step(seconds);
        MoveTanks(m_registry, m_physics, seconds);
        PutTanksOnGround(m_registry, m_ground);
        AddTrackPrints(m_registry, m_newTrackPrints);
        SwayHulls(m_registry, seconds);
        MoveWrecks(m_registry, m_physics, m_ground, seconds, m_newTrackPrints);
        MoveLooseParts(m_registry, m_ground, seconds);
        m_puffs.Update(seconds);
        m_debris.Update(seconds);
        m_waterMotion.StartTick();
        m_debris.Sink(m_ground, m_waterMotion);
        m_surfaceMarks.Update(seconds);
        m_shockWaves.Update(seconds);
        m_hitShock.Update(seconds);
        AddWaterEffects(m_registry, m_ground, seconds, m_effectRandom, m_puffs, m_debris, m_surfaceMarks, m_waterMotion);
        AddTrackEffects(m_registry, m_ground, seconds, m_effectRandom, m_puffs, m_debris);
        PushPlants(m_registry, m_shockWaves.GetBlasts(), m_ground, m_effectRandom, m_debris);
        for (const TreeBlow& blow : MovePlants(m_registry, m_physics, m_ground, seconds, m_effectRandom, m_debris))
            if (m_isCameraShakeOn && m_registry.all_of<Player>(blow.tank))
                m_camera.Push(blow.lostVelocity);
        BreakThings(m_registry, m_physics, m_ground, seconds, m_effectRandom, m_debris);
        AddExhaustSmoke(m_registry, seconds, m_effectRandom, m_puffs);
        UpdateFires(m_registry, m_time, seconds, m_effectRandom, m_puffs, m_glows);

        // Things break rarely, and nobody minds if a tank learns of it a little later.
        constexpr int TicksBetweenMapUpdates = 15;
        if (--m_ticksToMapUpdate <= 0)
        {
            UpdateDrivingMap(m_registry, m_drivingMap);
            m_ticksToMapUpdate = TicksBetweenMapUpdates;
        }

        m_camera.Look(m_isCameraFollowingAim ? FindLook(m_registry) : glm::vec2(0.0f));
        m_camera.Update(FindPlayers(), aspectRatio, seconds);
        FadeCrowns(m_registry, m_camera.GetCamera(aspectRatio, 1.0f).position, seconds);

        // Last, because the point under the mouse moves together with the camera.
        AimTurrets(m_registry, m_physics, m_camera.GetSteadyCamera(aspectRatio, 1.0f), aspectRatio);
        LookAround(m_registry, seconds, m_enemyRandom);
        if (m_result.has_value())
            ForgetPlayers(m_registry); // The battle is over, so the enemies go back to their posts
        else
            NoticePlayers(m_registry, m_physics, seconds);
        TurnTurrets(m_registry, seconds);
        UpdateTargetLocks(m_registry, m_physics, seconds);
        LetSeenEnemiesFire(m_registry, m_camera.GetWidestView(aspectRatio), aspectRatio);
        OrderEnemyFire(m_registry, m_physics, seconds);

        // The shells first: a new one starts at the end of the barrel.
        const std::vector<ShellHit> hits = m_shells.Update(m_physics, seconds);
        m_glows.Update(seconds);
        ImpactEffects impactEffects = CollectImpactEffects();
        if (!hits.empty())
            PoseAllTanks(m_registry, 1.0f); // The marks of the shells have to be where the armor is now
        for (const ShellHit& hit : hits)
        {
            AddShellImpact(m_registry, hit, m_ground, impactEffects);
            AddHitSounds(m_registry, hit, m_ground, m_newSounds);
            FeelHit(m_registry, hit); // First, so who is hit looks to the player and not to the explosion
            HearExplosion(m_registry, hit);
            HitThings(m_registry, m_physics, hit, m_effectRandom, m_debris);
            FellTrees(m_registry, m_physics, hit, m_ground, m_effectRandom, m_debris);
            if ((m_isPlayerInvulnerable || m_result.has_value()) &&
                m_registry.view<const Player>().contains(FindSolid(m_registry, hit.body)))
                continue;
            TakeDamage(hit, impactEffects);
        }
        BrushPlants(m_registry, m_shells.GetWays(), m_ground, m_effectRandom, m_debris);
        for (const Shot& shot : FireGuns(m_registry, m_physics, seconds, m_shells))
        {
            AddMuzzleBlast(m_registry, shot, m_ground, m_effectRandom, m_glows, m_puffs, m_shockWaves, m_waterMotion);
            const bool isOwnShot = m_registry.all_of<Player>(shot.tank);
            m_newSounds.push_back({.sound = isOwnShot ? Audio::Sound::Shot : Audio::Sound::ScoutShot,
                                   .place = isOwnShot ? std::nullopt : std::optional(shot.muzzle)});
            if (isOwnShot)
            {
                ++m_counts.shots;
                HearShot(m_registry, shot.muzzle);
                LetEnemiesFireBack(m_registry, shot.muzzle);
                if (m_isCameraShakeOn)
                    m_camera.Kick(-shot.direction);
            }
        }
        AddBreakingSounds(m_registry, seconds, m_newSounds);
        m_birdSongs.Update(m_registry, GetPlayerPlace(), seconds, m_newSounds);
        m_missionSigns.Update(m_missionStates, m_registry, m_physics, seconds, m_effectRandom, m_glows);
        if (m_result.has_value())
            return;

        const bool isPlayerLeft = !m_registry.view<const Player>().empty();
        if (isPlayerLeft)
            UpdateMissionStates();
        if (const std::optional<bool> isWon = FindOutcome(m_missionStates, isPlayerLeft); isWon.has_value())
            m_result = LevelResult{.isWon = *isWon, .time = m_time, .starSeconds = m_starSeconds, .counts = m_counts};
    }

    void GameSession::UpdateMissionStates()
    {
        const std::vector<MissionState> previousStates = m_missionStates;
        UpdateMissions(m_missions, m_registry, m_missionStates);
        for (std::size_t index = 0; index < m_missions.size(); ++index)
            if (m_missions[index].type == MissionType::ReachPlace && m_missionStates[index].result == MissionResult::Done &&
                previousStates[index].result != MissionResult::Done)
                m_newSounds.push_back(
                    {.sound = m_missionSigns.HasCrate(index) ? Audio::Sound::CrateReward : Audio::Sound::Circle});
    }

    ImpactEffects GameSession::CollectImpactEffects() noexcept
    {
        return ImpactEffects{.random = m_effectRandom,
                             .glows = m_glows,
                             .puffs = m_puffs,
                             .debris = m_debris,
                             .marks = m_surfaceMarks,
                             .waves = m_shockWaves,
                             .waterMotion = m_waterMotion,
                             .prints = m_newTrackPrints};
    }

    void GameSession::DestroyNearestEnemy()
    {
        const glm::vec3 player = FindPlayers();
        entt::entity nearest = entt::null;
        float shortest = 0.0f;
        for (const auto [tank, enemy, placement] : m_registry.view<const Enemy, const World::Placement>().each())
        {
            const float distance = glm::distance(placement.position, player);
            if (nearest == entt::null || distance < shortest)
            {
                nearest = tank;
                shortest = distance;
            }
        }
        if (nearest == entt::null)
            return;

        const glm::vec3 place = m_registry.get<World::Placement>(nearest).position;
        const glm::vec3 direction = shortest > 0.0f ? (place - player) / shortest : glm::vec3(0.0f, 0.0f, -1.0f);
        ImpactEffects effects = CollectImpactEffects();
        DestroyTank(nearest,
                    ShellHit{.position = place,
                             .direction = direction,
                             .side = -direction,
                             .body = m_registry.get<Physics::BodyHandle>(nearest)},
                    effects);
    }

    void GameSession::TakeDamage(const ShellHit& hit, ImpactEffects& effects)
    {
        const entt::entity tank = FindSolid(m_registry, hit.body);
        if (tank == entt::null || !m_registry.all_of<TankDamage>(tank))
            return;

        const float health = m_registry.get<TankDamage>(tank).health;
        const bool isDestroyed = DamageTank(m_registry, hit, m_effectRandom) != entt::null;
        if (const float lostHealth = health - m_registry.get<TankDamage>(tank).health; lostHealth > 0.0f)
        {
            if (m_registry.all_of<Player>(tank))
            {
                ++m_counts.hitsTaken;
                ShakePlayer(hit.direction, lostHealth);
            }
            else
            {
                ++m_counts.hits;
                m_hitSigns.Add(HitSign{.place = m_registry.get<World::Placement>(tank).position,
                                       .lostHealth = lostHealth,
                                       .isDestroyed = isDestroyed,
                                       .time = m_time});
            }
        }
        if (isDestroyed)
            DestroyTank(tank, hit, effects);
    }

    void GameSession::DestroyTank(entt::entity tank, const ShellHit& hit, ImpactEffects& effects)
    {
        const std::vector<WreckKind> kinds = FindWreckKinds(m_registry, tank, hit.direction, m_lastWreckKind);
        const auto number = static_cast<std::size_t>(m_effectRandom.Generate(0.0f, static_cast<float>(kinds.size())));
        m_lastWreckKind = kinds[std::min(number, kinds.size() - 1)];

        const glm::vec3 position = m_registry.get<World::Placement>(tank).position;
        const bool isPlayer = m_registry.all_of<Player>(tank);
        if (isPlayer)
            m_lastPlayerPlace = position;
        m_newSounds.push_back(
            {.sound = Audio::Sound::TankDestroyed, .place = isPlayer ? std::nullopt : std::optional(position)});
        AddTankExplosion(position, m_registry.get<World::Appearance>(tank).paintColor, m_ground, effects);
        WreckTank(m_registry, m_physics, tank, hit, *m_lastWreckKind, m_ground, m_effectRandom);

        if (!isPlayer)
            ++m_counts.destroyedEnemies;

        if (m_isCameraShakeOn)
        {
            // In meters per second, next to the tank and far away from it.
            constexpr float NearSpeed = 4.0f;
            constexpr float Reach = 22.0f; // In meters
            const float distance = glm::distance(position, FindPlayers());
            m_camera.Push(hit.direction * (NearSpeed * std::max(1.0f - distance / Reach, 0.0f)));
        }
    }

    void GameSession::ShakePlayer(const glm::vec3& direction, float lostHealth)
    {
        constexpr float KickStrength = 2.4f; // Of the recoil of a gun
        constexpr float PushSpeed = 3.0f;    // In meters per second

        m_hitShock.Add(lostHealth);
        if (!m_isCameraShakeOn)
            return;

        // The picture jumps at once, and the camera drifts after it.
        m_camera.Kick(direction, KickStrength);
        m_camera.Push(direction * PushSpeed);
    }

    void GameSession::Rest(float seconds)
    {
        m_previousTime = m_time;
        m_time += double{seconds};
        PutTanksOnGround(m_registry, m_ground); // One may stand in a brook
    }

    void GameSession::UpdateScene(Renderer::Scene& scene, float aspectRatio, float interpolationFactor)
    {
        PROFILE_ZONE("Update scene");

        scene.time = GetTime(interpolationFactor);
        scene.shock = m_hitShock.GetStrength(interpolationFactor);
        scene.camera = m_camera.GetCamera(aspectRatio, interpolationFactor);
        PoseAllTanks(m_registry, interpolationFactor);
        PosePlants(m_registry, interpolationFactor);
        PoseBreakables(m_registry, interpolationFactor);
        m_missionSigns.Pose(m_registry, interpolationFactor);
        World::CollectSceneObjects(m_registry, interpolationFactor, scene);
        scene.glows.clear();
        m_shells.Collect(m_models.shell, interpolationFactor, scene);
        m_glows.Collect(interpolationFactor, scene);
        m_missionSigns.Collect(m_registry, interpolationFactor, scene);
        CollectFires(m_registry, interpolationFactor, scene);
        m_shockWaves.Collect(interpolationFactor, scene);
        m_waterMotion.Take(scene);
        scene.interpolationFactor = interpolationFactor;

        std::vector<glm::vec3> playerPositions;
        for (const entt::entity tank : m_registry.view<const Player>())
            playerPositions.push_back(World::InterpolatePlacement(m_registry, tank, interpolationFactor).position);
        if (playerPositions.empty())
            playerPositions.push_back(m_lastPlayerPlace);

        // The old list goes back and keeps its memory.
        scene.newTrackPrints.clear();
        std::swap(scene.newTrackPrints, m_newTrackPrints);
        scene.areTracksErased = std::exchange(m_areTracksErased, false);

        m_puffs.Collect(glm::normalize(scene.camera.position - scene.camera.target), interpolationFactor, scene.puffs);
        m_debris.Collect(interpolationFactor, scene.debris);
        m_surfaceMarks.Collect(interpolationFactor, scene.surfaceMarks);

        scene.tape.clear();
        AddBorderTape(m_border, playerPositions, m_tapeVisibility, scene.time, scene.tape);

        scene.marks.clear();
        for (const auto [tank, enemy, lock, rig] : m_registry.view<const Enemy, const TargetLock, const TankRig>().each())
        {
            AddTargetCorners(FindTargetBox(m_registry, tank, rig, interpolationFactor),
                             GetLockShare(m_registry, tank, interpolationFactor), scene.camera, scene.marks);
        }

        // The aim stays on its target while the camera is pushed.
        const Renderer::Camera steadyCamera = m_camera.GetSteadyCamera(aspectRatio, interpolationFactor);
        for (const entt::entity tank : m_registry.view<const Player, const TankRig, const TankTurret>())
        {
            const PlayerAim aim = FindAim(m_registry, m_physics, tank, steadyCamera, aspectRatio, interpolationFactor);
            AddAimMarks(aim.point, FindBarrel(m_registry, tank, interpolationFactor),
                        AimLook{.size = m_aimSize,
                                .reloading = CalculateReloading(m_registry, tank),
                                .lockShare = GetLockShare(m_registry, tank, interpolationFactor)},
                        scene.camera, scene.marks);
            if (!m_hitSigns.GetAll().empty())
            {
                const HitSign& sign = m_hitSigns.GetAll().back();
                AddHitCross(aim.point, m_aimSize, static_cast<float>(std::max(scene.time - sign.time, 0.0)), sign.isDestroyed,
                            scene.camera, scene.marks);
            }
        }
    }
}
