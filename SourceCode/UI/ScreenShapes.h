#pragma once

#include "Renderer/Camera.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <optional>
#include <span>
#include <string>

// Shapes for the interface of the game, drawn with Dear ImGui.
namespace SmallCaliber::UI::Screen
{
    inline constexpr glm::vec3 White(1.0f);
    inline constexpr glm::vec3 Black(0.0f);

    // A color as it is on the screen.
    [[nodiscard]] constexpr glm::vec3 FromBytes(int red, int green, int blue)
    {
        return glm::vec3(static_cast<float>(red), static_cast<float>(green), static_cast<float>(blue)) / 255.0f;
    }

    [[nodiscard]] ImU32 ToColor(const glm::vec3& color, float alpha = 1.0f);
    [[nodiscard]] ImVec2 ToVector(glm::vec2 place);

    // Turns and resizes what is drawn around a point, and brings it onto the screen.
    struct View
    {
        glm::vec2 origin{0.0f}; // On the screen
        float scale = 1.0f;
        float angle = 0.0f; // In radians, clockwise

        [[nodiscard]] glm::vec2 Show(glm::vec2 place) const;

        // The same with another middle, seen from this one.
        [[nodiscard]] View Move(glm::vec2 place, float growth = 1.0f, float turn = 0.0f) const;
    };

    // The interface is made for 1920x1080 pixels. On other screens everything has to be multiplied with this.
    [[nodiscard]] float CalculateScale();

    // Where a point of the world is on the screen, in pixels. Nothing if it is behind the camera.
    [[nodiscard]] std::optional<glm::vec2> FindPlace(const Renderer::Camera& camera, float aspectRatio,
                                                     const glm::vec3& point);

    // Dear ImGui can draw rounded shapes only in one color, so the colors of their corners are changed afterwards. The smooth
    // edge keeps its transparency.
    class Gradient
    {
    public:
        explicit Gradient(ImDrawList& list);

        // Changes everything that was drawn since this object was made. Both places are on the screen.
        void Paint(glm::vec2 start, const glm::vec3& startColor, glm::vec2 end, const glm::vec3& endColor) const;

    private:
        ImDrawList* m_list;
        int m_firstVertex;
    };

    // A turned view does not turn the rectangle.
    void FillRectangle(ImDrawList& list, const View& view, glm::vec2 corner, glm::vec2 size, float radius, ImU32 color);

    // The corners have to be in the order of the clock.
    void FillPolygon(ImDrawList& list, const View& view, std::span<const glm::vec2> corners, ImU32 color);
    void FillConcavePolygon(ImDrawList& list, const View& view, std::span<const glm::vec2> corners, ImU32 color);

    struct NumberLook
    {
        glm::vec3 color{1.0f};
        glm::vec3 edgeColor{0.0f};
        float opacity = 1.0f;
    };

    // Made for the font Tektur; without a font, the one of the tools is used. The place is the left end of the middle line of
    // the digits. A turned view does not turn the text.
    void WriteNumber(ImDrawList& list, const View& view, glm::vec2 place, const std::string& text, float height,
                     const NumberLook& look, ImFont* font);
}
