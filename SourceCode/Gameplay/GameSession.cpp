#include "Gameplay/GameSession.h"

#include "Gameplay/TestGround.h"
#include "Platform/ExecutableDirectory.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>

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

        const std::expected<Renderer::ModelHandle, std::string> tankModel =
            renderSystem.AddModel(std::move(*tankData), "PlayerTank");
        if (!tankModel.has_value())
            return std::unexpected(tankModel.error());

        const entt::entity tank = registry.create();
        registry.emplace<World::Placement>(tank, World::Placement{.heading = glm::radians(-35.0f)});
        registry.emplace<World::Appearance>(tank, World::Appearance{.model = *tankModel, .paintColor = PlayerColor});

        World::LevelCamera camera(World::ViewSettings{}, TestGroundSize);
        camera.Reset(glm::vec3(0.0f), aspectRatio);

        return GameSession(std::move(registry), camera);
    }

    GameSession::GameSession(entt::registry registry, const World::LevelCamera& camera)
        : m_registry(std::move(registry))
        , m_camera(camera)
    {}

    void GameSession::FixedUpdate(const Input::TankControls& controls, float aspectRatio, float seconds)
    {
        constexpr float Speed = 20.0f; // In meters per second
        const glm::vec3 halfLevel(TestGroundSize.width * 0.5f, 0.0f, TestGroundSize.depth * 0.5f);

        // Up on the screen is -Z.
        const glm::vec3 direction(controls.moveDirection.x, 0.0f, -controls.moveDirection.y);
        m_viewPoint = glm::clamp(m_viewPoint + direction * (Speed * seconds), -halfLevel, halfLevel);

        m_camera.Update(m_viewPoint, aspectRatio, seconds);
    }

    void GameSession::UpdateScene(Renderer::Scene& scene, float aspectRatio, float interpolationFactor) const
    {
        scene.camera = m_camera.GetCamera(aspectRatio, interpolationFactor);
        World::CollectSceneObjects(m_registry, scene.objects);
    }
}
