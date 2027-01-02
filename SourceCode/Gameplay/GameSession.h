#pragma once

#include "Audio/Sound.h"
#include "Core/Math/RandomGenerator.h"
#include "Gameplay/BorderTape.h"
#include "Gameplay/DrivingMap.h"
#include "Gameplay/EnemyRanges.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/FlyingGlows.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/GameSounds.h"
#include "Gameplay/HitShock.h"
#include "Gameplay/HitSigns.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelBuilding.h"
#include "Gameplay/LevelItems.h"
#include "Gameplay/LevelResult.h"
#include "Gameplay/MissionSigns.h"
#include "Gameplay/Missions.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/ShellImpact.h"
#include "Gameplay/ShockWaves.h"
#include "Gameplay/StartPlace.h"
#include "Gameplay/SurfaceMarks.h"
#include "Gameplay/TankBalance.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankWreck.h"
#include "Gameplay/WaterMotion.h"
#include "Input/TankControls.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "Renderer/SceneLight.h"
#include "World/GroundMap.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // One level that is being played: everything in it and the camera that shows it.
    class GameSession
    {
    public:
        // Brings the models of the level to the renderer. The aspect ratio of the picture is width / height. Circling tanks
        // are only for the heavy scene, see HeavyScene.h.
        [[nodiscard]] static std::expected<GameSession, std::string> Create(Renderer::RenderSystem& renderSystem,
                                                                            const Level& level, float aspectRatio,
                                                                            bool areTanksCircling);

        // Begins the level again, without loading anything.
        void Restart(float aspectRatio);

        // Shows the level after it was changed. Everything stands as at the start then. Loads only what was not needed before,
        // so it takes a fraction of the time of Create(). After an error the game cannot go on.
        [[nodiscard]] std::expected<void, std::string> Rebuild(Renderer::RenderSystem& renderSystem, const Level& level,
                                                               float aspectRatio);

        // May be called at any time: all of this can be changed while the game runs.
        void SetBalance(const TankBalance& balance);
        void SetAimSize(float size) noexcept; // 1 is the usual one
        void SetAimAssist(bool isOn);
        void SetCameraShake(bool isOn) noexcept;
        void SetCameraFollowingAim(bool isFollowing) noexcept;
        void SetTapeVisibility(TapeVisibility visibility) noexcept;

        // The light that the designer of the level has chosen.
        [[nodiscard]] const Renderer::SceneLight& GetLevelLight() const noexcept;

        // The rectangle around the border.
        [[nodiscard]] World::LevelSize GetLevelSize() const noexcept;

        // Sees what the player sees after the last tick.
        [[nodiscard]] Renderer::Camera GetCamera(float aspectRatio) const;

        // Another one after every Rebuild().
        [[nodiscard]] std::uint32_t GetBuildNumber() const noexcept;

        // Where tanks can drive, a quarter of a second old at most.
        [[nodiscard]] const DrivingMap& GetDrivingMap() const noexcept;

        // The middle between the players, X and Z.
        [[nodiscard]] glm::vec2 GetPlayerPlace() const;

        // The enemies always have the same order.
        struct EnemyDriving
        {
            glm::vec2 place{0.0f};      // X and Z
            std::vector<glm::vec2> way; // From the place to the goal, empty if the tank does not drive
            bool isGoalReachable = true;
        };

        [[nodiscard]] std::vector<EnemyDriving> GetEnemyDriving() const;

        // The rectangle on the ground with which a tank or a wreck touches everything else.
        struct HullShape
        {
            glm::vec2 place{0.0f}; // X and Z
            float heading = 0.0f;  // Like World::Placement::heading
            glm::vec2 size{0.0f};
            bool isPlayer = false;
            bool isWreck = false;
        };

        [[nodiscard]] std::vector<HullShape> GetHullShapes(float interpolationFactor) const;

        // What an enemy sees and hears now.
        struct EnemySensing
        {
            glm::vec2 place{0.0f}; // X and Z
            float heading = 0.0f;  // Of the turret, like World::Placement::heading
            EnemyRanges ranges;
            bool isPlayerNoticed = false;
            bool isSuspicious = false; // Has noticed something shortly before
        };

        [[nodiscard]] std::vector<EnemySensing> GetEnemySensing() const;

        // As SetBalance() has given them, in the order of EnemyKind and without the conditions of the level.
        [[nodiscard]] const std::array<EnemyRanges, EnemyNames.size()>& GetUsualRanges() const noexcept;

        // Lets an enemy drive to a place and stay there, until the level begins again. The number is the one in
        // GetEnemyDriving().
        void SendEnemy(std::size_t number, glm::vec2 goal);

        // For the editor of the levels, see the functions with the same names in LevelItems.h.
        [[nodiscard]] std::optional<LevelItem> FindItemOnRay(const glm::vec3& origin, const glm::vec3& direction) const;
        [[nodiscard]] std::vector<std::array<glm::vec3, 4>> FindItemOutlines(const LevelItem& item) const;
        void ShowItemAt(const LevelItem& item, const ItemPlace& builtPlace, const ItemPlace& shownPlace);

        // For the editor, too. AddPreview() shows the plants, the props, the fences, the enemies and the blocks of a level,
        // which do not belong to this one, on the ground, and returns a box around all of them. Groves have to be grown
        // before. LoadAllModels() has to be called first; it does nothing the second time.
        [[nodiscard]] std::expected<void, std::string> LoadAllModels(Renderer::RenderSystem& renderSystem);
        Renderer::Bounds AddPreview(const Level& things, const World::GroundMap& ground, Renderer::Scene& scene) const;
        [[nodiscard]] const World::GroundMap& GetGround() const noexcept;

        // Shows a rectangle of the ground with other paint than the one of the level, which has to be the one of this session.
        // The groves stay as they are. After an error the game cannot go on.
        [[nodiscard]] std::expected<void, std::string> RepaintGround(Renderer::RenderSystem& renderSystem, const Level& level,
                                                                     const Renderer::ImageData* paint, glm::vec2 lowest,
                                                                     glm::vec2 highest);

        // What the first player wants. Called once per frame, before the ticks.
        void SetControls(const Input::TankControls& controls);

        // From FullPlayerHealth down to 0, when the tank of the first player is destroyed.
        [[nodiscard]] float GetPlayerHealth() const;

        // In the order of the level, without the missions that are not finished.
        [[nodiscard]] std::span<const MissionState> GetMissions() const noexcept;

        // Empty until the level is won or lost. Then the battle goes on without an end: nobody harms the players any more, and
        // the missions stay as they are.
        [[nodiscard]] const std::optional<LevelResult>& GetResult() const noexcept;

        // An enemy that has lost health and is not destroyed.
        struct HurtEnemy
        {
            std::uint32_t id = 0;  // Of this enemy alone, until the level begins again
            glm::vec3 place{0.0f}; // Above the tank, between the corners that show a target
            float health = 0.0f;
            float fullHealth = 0.0f;
        };

        // As the camera sees them between the last two ticks.
        [[nodiscard]] std::vector<HurtEnemy> FindHurtEnemies(const Renderer::Camera& camera, float interpolationFactor) const;

        // The last hits of the players.
        [[nodiscard]] std::span<const HitSign> GetHitSigns() const noexcept;

        // Since the start of the level, between the last two ticks.
        [[nodiscard]] double GetTime(float interpolationFactor) const noexcept;

        // What could be heard since the last call, wherever it was.
        [[nodiscard]] std::vector<Audio::SoundEvent> TakeSounds();

        // What goes on and is heard all the time, after the last tick.
        [[nodiscard]] std::vector<Audio::SoundLoop> FindSoundLoops() const;

        // For measurements, which must not end with the tank. Shells still hit it, but do no harm.
        void SetPlayerInvulnerable(bool isInvulnerable) noexcept;

        // For measurements, too: the nearest enemy explodes as after a hit by the player.
        void DestroyNearestEnemy();

        // See World::LevelCamera.
        void ZoomCamera(float notches) noexcept;
        void ToggleCameraZoom() noexcept;

        // One step of the simulation.
        void FixedUpdate(float aspectRatio, float seconds);

        // The same for a level that nobody plays: everything stands still, only the wind and the water go on.
        void Rest(float seconds);

        // Describes the level for the renderer as it is between the last two ticks, see Core::FixedTimestep. The aim does not
        // wait for a tick: it is where the controls of this frame say.
        void UpdateScene(Renderer::Scene& scene, float aspectRatio, float interpolationFactor);

    private:
        struct TankModel
        {
            Renderer::ModelHandle handle;
            TankRig rig;
        };

        // Stay on the video card as long as the session.
        struct Models
        {
            LevelModels level;
            TankModel player;
            std::array<TankModel, EnemyNames.size()> enemies; // Found by the number of the kind
            Renderer::ModelHandle shell;
        };

        // Everything that is made from the level alone.
        struct Content
        {
            entt::registry registry;
            Physics::PhysicsWorld physics;
            World::GroundMap ground;
            DrivingMap drivingMap;
        };

        // The name of the file without ".glb". The exhaust is where TankRig has it.
        [[nodiscard]] static std::expected<TankModel, std::string> LoadTank(Renderer::RenderSystem& renderSystem,
                                                                            std::string_view name, const glm::vec3& exhaust);

        // The shown ground is the one of BuildLevel().
        [[nodiscard]] static std::expected<Content, std::string> CreateContent(Renderer::RenderSystem& renderSystem,
                                                                               const Level& level, Models& models,
                                                                               const World::GroundMap* shownGround);

        static void AddPlayer(entt::registry& registry, Physics::PhysicsWorld& physics, const TankModel& model,
                              const StartPlace& start);

        // In the order of the level.
        static void AddEnemies(entt::registry& registry, Physics::PhysicsWorld& physics, std::span<const TankModel> models,
                               std::span<const EnemyPlace> places);

        // Explodes, and a wreck takes its place.
        void DestroyTank(entt::entity tank, const ShellHit& hit, ImpactEffects& effects);

        // Where the effects of a hit go.
        [[nodiscard]] ImpactEffects CollectImpactEffects() noexcept;

        // Takes the health of a tank, and everything that follows from it.
        void TakeDamage(const ShellHit& hit, ImpactEffects& effects);

        // A player has lost health.
        void ShakePlayer(const glm::vec3& direction, float lostHealth);

        // Updates the missions, and a player who has come to a place hears it.
        void UpdateMissionStates();

        // Where the players are. After their end, where the last of them was.
        [[nodiscard]] glm::vec3 FindPlayers() const;

        GameSession(Models models, Content content, const Level& level, float aspectRatio);

        Models m_models;
        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        World::GroundMap m_ground;
        DrivingMap m_drivingMap;
        std::uint32_t m_buildNumber = 0;
        int m_ticksToMapUpdate = 0;
        Renderer::SceneLight m_light;
        std::vector<BorderCorner> m_border;
        StartPlace m_playerStart;
        std::vector<EnemyPlace> m_enemies; // As the level has them
        LevelTexts m_texts;
        std::vector<Mission> m_missions;           // Without those that are not finished
        std::vector<MissionState> m_missionStates; // In the same order
        MissionSigns m_missionSigns;
        std::optional<int> m_starSeconds;
        BattleCounts m_counts;
        std::optional<LevelResult> m_result;
        TankBalance m_balance;
        std::optional<WreckKind> m_lastWreckKind;
        glm::vec3 m_lastPlayerPlace{0.0f}; // Where a player was destroyed
        bool m_isPlayerInvulnerable = false;
        SenseConditions m_senseConditions;
        World::LevelSize m_levelSize;
        World::LevelCamera m_camera;
        float m_aimSize = 1.0f;
        bool m_isCameraShakeOn = true;
        bool m_isCameraFollowingAim = true;
        TapeVisibility m_tapeVisibility = TapeVisibility::NearPlayers;

        // Since the start of the level at the last two ticks, in seconds.
        double m_previousTime = 0.0;
        double m_time = 0.0;

        // What the renderer does not know yet.
        std::vector<Renderer::TrackPrint> m_newTrackPrints;
        bool m_areTracksErased = true;

        std::vector<Audio::SoundEvent> m_newSounds; // Nobody has taken them yet
        BirdSongs m_birdSongs;
        float m_tickLength = 1.0f; // Of the last tick, in seconds

        FlyingShells m_shells;
        FlyingGlows m_glows;
        ShockWaves m_shockWaves;
        WaterMotion m_waterMotion;
        HitShock m_hitShock;
        HitSigns m_hitSigns;

        // What the tanks throw up.
        PuffCloud m_puffs;
        FlyingDebris m_debris;
        SurfaceMarks m_surfaceMarks;
        Core::RandomGenerator m_effectRandom;

        Core::RandomGenerator m_enemyRandom; // A generator of its own, so that effects do not change what the enemies do
    };
}
