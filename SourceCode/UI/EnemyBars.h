#pragma once

#include "Renderer/Camera.h"
#include "UI/EnemyBarsMotion.h"

namespace SmallCaliber::UI
{
    // Draws a small bar above every enemy that was hit. One cell is one shell. The time is the one of the level. Called
    // between Platform::DebugInterface::StartFrame() and the drawing of the frame.
    void DrawEnemyBars(const EnemyBarsMotion& motion, double time, const Renderer::Camera& camera, float aspectRatio);
}
