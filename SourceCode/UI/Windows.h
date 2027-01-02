#pragma once

#include <imgui.h>

namespace SmallCaliber::UI
{
    // Like the functions of Dear ImGui with these names, but the titles and headings are bold. EndWindow() has to be called in
    // any case, EndDialog() only if BeginDialog() has returned true.
    [[nodiscard]] bool BeginWindow(const char* title, bool* isOpen = nullptr, ImGuiWindowFlags flags = 0);
    void EndWindow();
    [[nodiscard]] bool BeginDialog(const char* title, ImGuiWindowFlags flags = 0);
    void EndDialog();

    // A heading that hides everything below it with a click. Returns true if that should be drawn.
    [[nodiscard]] bool DrawSectionHeading(const char* name);
}
