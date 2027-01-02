#pragma once

#include "Editor/LevelPainter.h"
#include "Gameplay/GameSession.h"
#include "Renderer/Camera.h"
#include "UI/DrivingViewSettings.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>

namespace SmallCaliber::Editor
{
    // Draws over the level where tanks can drive, with a window that explains the colors, and which way they would take.
    // The hulls of the tanks are drawn as rectangles, because with them they touch things. Also draws what the enemies see and
    // hear: the line around it is white, orange if they are suspicious and red if they notice the player; a thin blue one
    // shows how far they hear a shot. The camera is the one of the picture.
    class DrivingView
    {
    public:
        // Also sends the enemies if the settings say so. For one frame, and only while the level is played.
        void Draw(const UI::DrivingViewSettings& settings, Gameplay::GameSession& session, const Renderer::Camera& camera,
                  float aspectRatio, float interpolationFactor);

    private:
        void SendEnemies(const LevelPainter& painter, Gameplay::GameSession& session, glm::vec2 mouse);

        // See Gameplay::GameSession::GetEnemyDriving().
        std::optional<std::size_t> m_chosenEnemy;
    };
}
