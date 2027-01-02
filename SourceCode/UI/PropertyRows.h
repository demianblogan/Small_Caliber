#pragma once

#include <glm/vec3.hpp>

namespace SmallCaliber::UI
{
    // Rows with the name at the left and the field at the right, for a window that is open already. Those that return a bool
    // return true if the value was changed in this frame.

    struct NumberLimits
    {
        float min = 0.0f;
        float max = 0.0f;            // The same as the minimum: no limits
        float step = 1.0f;           // Of the buttons
        const char* format = "%.1f"; // With the unit
    };

    // Starts a row: the next field takes the rest of its width. The tooltip belongs to the name and may be nullptr.
    void DrawRowName(const char* name, const char* tooltip = nullptr);

    // A field with the buttons - and +. The mouse pulls the number to the left and to the right, a click lets one type it.
    [[nodiscard]] bool DrawNumberRow(const char* name, float& value, const NumberLimits& limits,
                                     const char* tooltip = nullptr);
    [[nodiscard]] bool DrawNumberRow(const char* name, int& value, const NumberLimits& limits, const char* tooltip = nullptr);

    void DrawSliderRow(const char* name, float& value, float min, float max, const char* format);
    void DrawSliderRow(const char* name, int& value, int min, int max, const char* format);

    [[nodiscard]] bool DrawCheckboxRow(const char* name, bool& value, const char* tooltip = nullptr);

    // A field with the color; a click on it opens a window where another one can be chosen. The color is in linear numbers.
    [[nodiscard]] bool DrawColorRow(const char* name, glm::vec3& color);
}
