#pragma once

#include <imgui.h>

namespace SmallCaliber::Platform
{
    // How the windows of our own tools look: deep green panels that get darker towards the bottom, and light green for what is
    // chosen.
    //
    // Dear ImGui fills every shape with one color. So the style gives the parts that should have a gradient colors that are
    // used for nothing else, and PaintGradients() replaces them in the finished picture. No window has to know about it.

    // Sets the colors and the sizes for a scale of 1.
    void ApplyLook(ImGuiStyle& style);

    // Called once per frame between ImGui::Render() and the drawing.
    void PaintGradients(ImDrawData& data);

    // For a bar at the edge of the screen, which is lighter than the other panels.
    [[nodiscard]] ImU32 GetBarColor() noexcept;

    // Between these two a button looks chosen.
    void PushChosenButton();
    void PopChosenButton();

    // The same for ImGui::Selectable() in a list.
    void PushChosenRow();
    void PopChosenRow();

    // For headings. Null without the file of the font, then they look like the text.
    void SetHeadingFont(ImFont* font) noexcept;
    [[nodiscard]] ImFont* GetHeadingFont() noexcept;
}
