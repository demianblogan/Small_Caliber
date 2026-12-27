#include "Gameplay/GameSession.h"

#include "Gameplay/AimMarks.h"
#include "Gameplay/Player.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TestGround.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/vec3.hpp>

#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr glm::vec3 PlayerColor(0.020f, 0.150f, 0.620f); // In linear numbers

        BarrelView FindBarrel(const entt::registry& registry, entt::entity tank, float interpolationFactor)
        {
            const TankRig& rig = registry.get<TankRig>(tank);
            const glm::vec3 position = World::InterpolatePlacement(registry, tank, interpolationFactor).position;

            return BarrelView{
                .position = position + glm::vec3(0.0f, rig.muzzleHeight, 0.0f),
                .heading = InterpolateHeading(registry.get<TankTurret>(tank), interpolationFactor),
                .muzzleDistance = rig.muzzleDistance,
            };
        }
    }

    std::expected<GameSession, std::string> GameSession::Create(Renderer::RenderSystem& renderSystem, float aspectRatio)
    {
        entt::registry registry;
        Physics::PhysicsWorld physics;
        if (const auto created = CreateTestGround(registry, physics, renderSystem); !created.has_value())
            return std::unexpected(created.error());

        std::expected<Renderer::ModelData, std::string> tankData =
            Renderer::LoadModel(Platform::GetExecutableDirectory() / "Assets" / "Models" / "PlayerTank.glb");
        if (!tankData.has_value())
            return std::unexpected(tankData.error());

        std::expected<TankRig, std::string> rig = CreateTankRig(*tankData);
        if (!rig.has_value())
            return std::unexpected(rig.error());

        const std::expected<Renderer::ModelHandle, std::string> tankModel =
            renderSystem.AddModel(std::move(*tankData), "PlayerTank");
        if (!tankModel.has_value())
            return std::unexpected(tankModel.error());

        const entt::entity tank = registry.create();
        registry.emplace<World::Placement>(tank);
        registry.emplace<World::Appearance>(tank, World::Appearance{.model = *tankModel, .paintColor = PlayerColor});
        registry.emplace<World::PreviousPlacement>(tank);
        registry.emplace<World::Pose>(tank);
        registry.emplace<Physics::BodyHandle>(tank, physics.AddMovingBox(Physics::Box{.size = rig->hullSize}));
        registry.emplace<TankRig>(tank, std::move(*rig));
        registry.emplace<TankTracks>(tank);
        registry.emplace<TankDrive>(tank);
        registry.emplace<TankTurret>(tank);
        registry.emplace<Player>(tank, Player{.number = 0});

        World::LevelCamera camera(World::ViewSettings{}, TestGroundSize);
        camera.Reset(FindMiddleOfPlayers(registry), aspectRatio);

        return GameSession(std::move(registry), std::move(physics), camera);
    }

    GameSession::GameSession(entt::registry registry, Physics::PhysicsWorld physics, const World::LevelCamera& camera)
        : m_registry(std::move(registry))
        , m_physics(std::move(physics))
        , m_camera(camera)
    {}

    void GameSession::Restart(float aspectRatio)
    {
        for (const auto& [tank, body, tracks, drive] :
             m_registry.view<const Physics::BodyHandle, TankTracks, TankDrive>().each())
        {
            m_physics.SetPlace(body, glm::vec3(0.0f), 0.0f);
            m_registry.replace<World::Placement>(tank);
            m_registry.replace<World::PreviousPlacement>(tank);
            m_registry.replace<TankTurret>(tank);
            drive = TankDrive{.handling = drive.handling};
            tracks = TankTracks{.distanceFromMiddle = tracks.distanceFromMiddle};
        }

        m_previousTime = 0.0;
        m_time = 0.0;
        m_camera.Reset(FindMiddleOfPlayers(m_registry), aspectRatio);
    }

    void GameSession::SetBalance(const TankBalance& balance)
    {
        SetPlayerHandling(m_registry, balance.player);
    }

    void GameSession::SetAimSettings(const AimSettings& settings) noexcept
    {
        m_aimSettings = settings;
    }

    void GameSession::SetTapeVisibility(TapeVisibility visibility) noexcept
    {
        m_tapeVisibility = visibility;
    }

    const Renderer::SceneLight& GameSession::GetLevelLight() const noexcept
    {
        return TestGroundLight;
    }

    void GameSession::SetControls(const Input::TankControls& controls)
    {
        ApplyControls(m_registry, 0, controls);
    }

    void GameSession::FixedUpdate(float aspectRatio, float seconds)
    {
        m_previousTime = m_time;
        m_time += double{seconds};

        World::RememberPlacements(m_registry);
        DriveTanks(m_registry, m_physics, seconds);
        m_physics.Step(seconds);
        MoveTanks(m_registry, m_physics, seconds);

        m_camera.Update(FindMiddleOfPlayers(m_registry), aspectRatio, seconds);

        // Last, because the point under the mouse moves together with the camera.
        AimTurrets(m_registry, m_camera.GetCamera(aspectRatio, 1.0f), aspectRatio);
        TurnTurrets(m_registry, seconds);
    }

    void GameSession::UpdateScene(Renderer::Scene& scene, float aspectRatio, float interpolationFactor)
    {
        scene.time = glm::mix(m_previousTime, m_time, double{interpolationFactor});
        scene.camera = m_camera.GetCamera(aspectRatio, interpolationFactor);
        PoseTanks(m_registry, interpolationFactor);
        World::CollectSceneObjects(m_registry, interpolationFactor, scene);

        std::vector<glm::vec3> playerPositions;
        for (const entt::entity tank : m_registry.view<const Player>())
            playerPositions.push_back(World::InterpolatePlacement(m_registry, tank, interpolationFactor).position);

        scene.tape.clear();
        AddBorderTape(TestGroundSize, playerPositions, m_tapeVisibility, scene.time, scene.tape);

        scene.marks.clear();
        for (const entt::entity tank : m_registry.view<const Player, const TankRig, const TankTurret>())
        {
            const glm::vec3 aimPoint = FindAimPoint(m_registry, tank, scene.camera, aspectRatio, interpolationFactor);
            AddAimMarks(aimPoint, FindBarrel(m_registry, tank, interpolationFactor), m_aimSettings, scene.camera, scene.marks);
        }
    }
}
