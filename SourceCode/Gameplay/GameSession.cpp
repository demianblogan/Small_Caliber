#include "Gameplay/GameSession.h"

#include "Gameplay/AimMarks.h"
#include "Gameplay/Player.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TestGround.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/Camera.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/vec3.hpp>

#include <utility>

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
        if (const auto created = CreateTestGround(registry, renderSystem); !created.has_value())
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

        const float aimHeight = rig->muzzleHeight;
        const entt::entity tank = registry.create();
        registry.emplace<World::Placement>(tank);
        registry.emplace<World::Appearance>(tank, World::Appearance{.model = *tankModel, .paintColor = PlayerColor});
        registry.emplace<World::PreviousPlacement>(tank);
        registry.emplace<World::Pose>(tank);
        registry.emplace<TankRig>(tank, std::move(*rig));
        registry.emplace<TankTracks>(tank);
        registry.emplace<TankDrive>(tank);
        registry.emplace<TankTurret>(tank);
        registry.emplace<Player>(tank, Player{.number = 0});

        World::LevelCamera camera(World::ViewSettings{}, TestGroundSize);
        camera.Reset(FindMiddleOfPlayers(registry), aspectRatio);

        return GameSession(std::move(registry), camera, aimHeight);
    }

    GameSession::GameSession(entt::registry registry, const World::LevelCamera& camera, float aimHeight)
        : m_registry(std::move(registry))
        , m_camera(camera)
        , m_aimHeight(aimHeight)
    {}

    void GameSession::SetBalance(const TankBalance& balance)
    {
        SetPlayerHandling(m_registry, balance.player);
    }

    void GameSession::SetAimSettings(const AimSettings& settings) noexcept
    {
        m_aimSettings = settings;
    }

    void GameSession::FixedUpdate(const Input::TankControls& controls, float aspectRatio, float seconds)
    {
        World::RememberPlacements(m_registry);
        ApplyControls(m_registry, 0, controls);
        DriveTanks(m_registry, TestGroundSize, seconds);

        m_camera.Update(FindMiddleOfPlayers(m_registry), aspectRatio, seconds);

        // Last, because the point under the mouse moves together with the camera.
        const Renderer::Camera camera = m_camera.GetCamera(aspectRatio, 1.0f);
        AimTurret(m_registry, 0, Renderer::FindPointAtHeight(camera, aspectRatio, controls.aimPlace, m_aimHeight));
        TurnTurrets(m_registry, seconds);
    }

    void GameSession::UpdateScene(Renderer::Scene& scene, const Input::TankControls& controls, float aspectRatio,
                                  float interpolationFactor)
    {
        scene.camera = m_camera.GetCamera(aspectRatio, interpolationFactor);
        PoseTanks(m_registry, interpolationFactor);
        World::CollectSceneObjects(m_registry, interpolationFactor, scene);

        const glm::vec3 aimPoint = Renderer::FindPointAtHeight(scene.camera, aspectRatio, controls.aimPlace, m_aimHeight);
        scene.marks.clear();
        for (const entt::entity tank : m_registry.view<const Player, const TankRig, const TankTurret>())
            AddAimMarks(aimPoint, FindBarrel(m_registry, tank, interpolationFactor), m_aimSettings, scene.camera, scene.marks);
    }
}
