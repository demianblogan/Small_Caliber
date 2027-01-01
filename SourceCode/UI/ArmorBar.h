#pragma once

#include "UI/ArmorBarMotion.h"

struct ImFont;

namespace SmallCaliber::UI
{
    // Draws the armor of the player at the bottom of the screen: a plate of armor, ten cells and the number. Called between
    // Platform::DebugInterface::StartFrame() and the drawing of the frame. Without a font, the one of the tools is used.
    void DrawArmorBar(const ArmorBarMotion& motion, ImFont* font);
}
