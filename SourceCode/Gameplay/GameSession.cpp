#include "Gameplay/GameSession.h"

#include "Gameplay/Player.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TestGround.h"
#include "Platform/ExecutableDirectory.h"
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

        const entt::entity tank = registry.create();
        registry.emplace<World::Placement>(tank);
        registry.emplace<World::Appearance>(tank, World::Appearance{.model = *tankModel, .paintColor = PlayerColor});
        registry.emplace<World::PreviousPlacement>(tank);
        registry.emplace<World::Pose>(tank);
        registry.emplace<TankRig>(tank, std::move(*rig));
        registry.emplace<TankTracks>(tank);
        registry.emplace<TankDrive>(tank);
        registry.emplace<Player>(tank, Player{.number = 0});

        World::LevelCamera camera(World::ViewSettings{}, TestGroundSize);
        camera.Reset(FindMiddleOfPlayers(registry), aspectRatio);

        return GameSession(std::move(registry), camera);
    }

    GameSession::GameSession(entt::registry registry, const World::LevelCamera& camera)
        : m_registry(std::move(registry))
        , m_camera(camera)
    {}

    void GameSession::SetBalance(const TankBalance& balance)
    {
        SetPlayerHandling(m_registry, balance.player);
    }

    void GameSession::FixedUpdate(const Input::TankControls& controls, float aspectRatio, float seconds)
    {
        World::RememberPlacements(m_registry);
        ApplyControls(m_registry, 0, controls);
        DriveTanks(m_registry, TestGroundSize, seconds);

        m_camera.Update(FindMiddleOfPlayers(m_registry), aspectRatio, seconds);
    }

    void GameSession::UpdateScene(Renderer::Scene& scene, float aspectRatio, float interpolationFactor)
    {
        scene.camera = m_camera.GetCamera(aspectRatio, interpolationFactor);
        PoseTanks(m_registry, interpolationFactor);
        World::CollectSceneObjects(m_registry, interpolationFactor, scene);
    }
}
