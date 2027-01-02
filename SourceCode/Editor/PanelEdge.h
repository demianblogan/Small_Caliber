#pragma once

#include <imgui.h>

namespace SmallCaliber::Editor
{
    // The panel throws a soft shadow on the level beside it. Called inside of its window.
    void DrawPanelShadow(ImGuiDir side);

    struct PanelPull
    {
        bool isChanged = false;
        bool isReset = false; // By a double click. The caller gives the panel its usual size
    };

    // The inner edge of a panel at the side of the picture, which can be pulled with the mouse. Called inside of its window
    // before everything else. The size is the width or the height of the panel in pixels.
    [[nodiscard]] PanelPull DrawPanelEdge(ImGuiDir side, float& size, float min, float max);
}
