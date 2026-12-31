#pragma once

#include "Gameplay/GameSession.h"
#include "Renderer/Camera.h"
#include "UI/DrivingViewSettings.h"

namespace SmallCaliber::Editor
{
    // Draws over the level where tanks can drive and which way they would take: red is closed, yellow right beside it, orange
    // can be crushed, green are small trees, blue is water. Open ground has no color. The camera is the one of the picture.
    void DrawDrivingView(const UI::DrivingViewSettings& settings, const Gameplay::GameSession& session,
                         const Renderer::Camera& camera, float aspectRatio);
}
