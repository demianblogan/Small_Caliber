#pragma once

#include "Gameplay/AimSettings.h"
#include "Gameplay/TankBalance.h"
#include "Input/TankControls.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>

#include <expected>
#include <string>

namespace SmallCaliber::Gameplay
{
    // One level that is being played: everything in it and the camera that shows it.
    class GameSession
    {
    public:
        // Brings the models of the level to the renderer. The aspect ratio of the picture is width / height.
        [[nodiscard]] static std::expected<GameSession, std::string> Create(Renderer::RenderSystem& renderSystem,
                                                                            float aspectRatio);

        // May be called at any time: both can be changed while the game runs.
        void SetBalance(const TankBalance& balance);
        void SetAimSettings(const AimSettings& settings) noexcept;

        // One step of the simulation. The controls are those of the first player.
        void FixedUpdate(const Input::TankControls& controls, float aspectRatio, float seconds);

        // Describes the level for the renderer as it is between the last two ticks, see Core::FixedTimestep. The aim does not
        // wait for a tick: it is where the controls of this frame say.
        void UpdateScene(Renderer::Scene& scene, const Input::TankControls& controls, float aspectRatio,
                         float interpolationFactor);

    private:
        GameSession(entt::registry registry, const World::LevelCamera& camera, float aimHeight);

        entt::registry m_registry;
        World::LevelCamera m_camera;

        // Shells fly at the height of the barrel. The player aims at a point there and not on the ground, or the shell would
        // miss what is seen under the aim.
        float m_aimHeight = 0.0f;
        AimSettings m_aimSettings;
    };
}
