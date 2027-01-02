#pragma once

#include "Renderer/Camera.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Editor
{
    // Where the mouse is in the picture: (0, 0) in its middle and (1, 1) in its upper right corner.
    [[nodiscard]] glm::vec2 FindMouse();

    // The point of the ground under the mouse, X and Z.
    [[nodiscard]] glm::vec2 FindMouseOnGround(const Renderer::Camera& camera, float aspectRatio);

    // The right button was let go over the level, and it has not pulled the view: whatever hangs at the mouse is given up.
    [[nodiscard]] bool IsRightClicked();

    // X and Z become a point of the world.
    [[nodiscard]] glm::vec3 PutOnGround(glm::vec2 place);

    // A closed line on the ground. The heading is in radians, counter-clockwise from above.
    [[nodiscard]] std::vector<glm::vec3> CreateEllipse(glm::vec2 middle, glm::vec2 radii, float heading);

    // For what hangs at the mouse and is not on the level yet. The width is in heights of the text.
    inline constexpr ImU32 PlaceMarkColor = IM_COL32(93, 255, 159, 255);
    inline constexpr float PlaceMarkWidth = 0.14f;

    // A button that is green as long as it is chosen.
    [[nodiscard]] bool DrawChoice(const char* label, bool isChosen);

    // Draws lines and text over the level and under all windows. For one frame.
    class LevelPainter
    {
    public:
        // The aspect ratio of the picture is width / height.
        LevelPainter(const Renderer::Camera& camera, float aspectRatio);

        // Where a point of the world is on the screen. Nothing if it is behind the camera.
        [[nodiscard]] std::optional<ImVec2> FindPlace(const glm::vec3& point) const;

        // Near enough to take hold of what is there.
        [[nodiscard]] bool IsMouseAt(const glm::vec3& point) const;

        // Unlike an outline, a long line is still seen where it is not behind the camera.
        void DrawLine(const glm::vec3& start, const glm::vec3& end, ImU32 color, float width) const;

        // With a dark edge. The radius is in heights of the text.
        void DrawDot(const glm::vec3& point, float radius, ImU32 color) const;

        // Closed. The width is in heights of the text. Is left out if a part of it is behind the camera.
        void DrawOutline(std::span<const glm::vec3> points, ImU32 color, float width) const;

        // White on a dark plate, readable on everything. The place is the one of the upper left corner of the text.
        static void DrawText(ImVec2 place, const char* text);

        // Covers everything that is seen of the ground outside of a rectangle around the origin. The size is in meters.
        static void HideOutside(const Renderer::Camera& camera, float aspectRatio, glm::vec2 size);

    private:
        glm::mat4 m_toPicture;
    };
}
