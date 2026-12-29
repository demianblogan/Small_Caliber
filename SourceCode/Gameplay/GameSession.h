#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/AimSettings.h"
#include "Gameplay/BorderTape.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/Level.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/SurfaceMarks.h"
#include "Gameplay/TankBalance.h"
#include "Input/TankControls.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "Renderer/SceneLight.h"
#include "World/GroundMap.h"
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
        // Brings the models of the level to the renderer. The aspect ratio of the picture is width / height. Circling tanks
        // are only for the heavy scene, see HeavyScene.h.
        [[nodiscard]] static std::expected<GameSession, std::string> Create(Renderer::RenderSystem& renderSystem,
                                                                            const Level& level, float aspectRatio,
                                                                            bool areTanksCircling);

        // Begins the level again, without loading anything.
        void Restart(float aspectRatio);

        // May be called at any time: all of this can be changed while the game runs.
        void SetBalance(const TankBalance& balance);
        void SetAimSettings(const AimSettings& settings) noexcept;
        void SetTapeVisibility(TapeVisibility visibility) noexcept;

        // The light that the designer of the level has chosen.
        [[nodiscard]] const Renderer::SceneLight& GetLevelLight() const noexcept;

        // The rectangle around the border.
        [[nodiscard]] World::LevelSize GetLevelSize() const noexcept;

        // Sees what the player sees after the last tick.
        [[nodiscard]] Renderer::Camera GetCamera(float aspectRatio) const;

        // What the first player wants. Called once per frame, before the ticks.
        void SetControls(const Input::TankControls& controls);

        // One step of the simulation.
        void FixedUpdate(float aspectRatio, float seconds);

        // The same for a level that nobody plays: everything stands still, only the wind and the water go on.
        void Rest(float seconds);

        // Describes the level for the renderer as it is between the last two ticks, see Core::FixedTimestep. The aim does not
        // wait for a tick: it is where the controls of this frame say.
        void UpdateScene(Renderer::Scene& scene, float aspectRatio, float interpolationFactor);

    private:
        GameSession(entt::registry registry, Physics::PhysicsWorld physics, World::GroundMap ground,
                    const Renderer::SceneLight& light, std::vector<BorderCorner> border, World::LevelSize levelSize,
                    const World::LevelCamera& camera);

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        World::GroundMap m_ground;
        Renderer::SceneLight m_light;
        std::vector<BorderCorner> m_border;
        World::LevelSize m_levelSize;
        World::LevelCamera m_camera;
        AimSettings m_aimSettings;
        TapeVisibility m_tapeVisibility = TapeVisibility::NearPlayers;

        // Since the start of the level at the last two ticks, in seconds.
        double m_previousTime = 0.0;
        double m_time = 0.0;

        // What the renderer does not know yet.
        std::vector<Renderer::TrackPrint> m_newTrackPrints;
        bool m_areTracksErased = true;

        // What the tanks throw up.
        PuffCloud m_puffs;
        FlyingDebris m_debris;
        SurfaceMarks m_surfaceMarks;
        Core::RandomGenerator m_effectRandom;
    };
}
