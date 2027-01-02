#pragma once

#include <imgui.h>

#include <string_view>

namespace SmallCaliber::Editor
{
    // The panel at the right edge of the picture with everything that can be changed of one thing. Only one thing is shown at
    // a time. Its rows are those of UI/PropertyRows.h.

    // In percent of the height of the text, see UI::EditorSettings. The designer changes it by pulling the edge of the panel.
    void SetInspectorWidth(int width) noexcept;
    [[nodiscard]] int GetInspectorWidth() noexcept;

    // The second line says what the thing is and may be empty. EndInspector() has to follow in any case, and nothing may be
    // drawn in between if it returns false.
    [[nodiscard]] bool BeginInspector(std::string_view name, std::string_view description);
    void EndInspector();

    // A part of the panel with a name. A click on the name hides it. Returns true if it is open.
    [[nodiscard]] bool BeginSection(const char* name);

    // A smaller name inside of a section, with a line behind it.
    void DrawSubheading(const char* name);

    // A text that can be clicked and breaks into lines if it is long. The number is its own one in the list. Returns true
    // after a click.
    [[nodiscard]] bool DrawTextChoice(int number, const char* text, bool isChosen, ImU32 color);

    // Small gray lines below each other: what the mouse and the keys do at this moment.
    void DrawKeys(const char* text);
}
