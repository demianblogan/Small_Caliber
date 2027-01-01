#pragma once

#include "Gameplay/HitSigns.h"
#include "Renderer/Camera.h"

#include <span>

struct ImFont;

namespace SmallCaliber::UI
{
    // Lets the health that an enemy has lost fly up beside it. The time is the one of the level. Called
    // between Platform::DebugInterface::StartFrame() and the drawing of the frame. Without a font, the one of the tools is
    // used.
    void DrawDamageNumbers(std::span<const Gameplay::HitSign> signs, double time, const Renderer::Camera& camera,
                           float aspectRatio, ImFont* font);
}
