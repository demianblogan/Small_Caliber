#pragma once

#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // The place the world is seen from. Lengths are in meters, angles in radians.
    struct Camera
    {
        glm::vec3 position{0.0f, 13.0f, 7.5f};

        // The point in the middle of the picture. It must not be right above or below the camera.
        glm::vec3 target{0.0f};

        // The angle between the upper and the lower edge of the picture. A wider window shows more at the sides.
        float verticalFieldOfView = glm::radians(35.0f);

        // Only what lies between these distances is drawn.
        float nearDistance = 0.1f;
        float farDistance = 100.0f;
    };

    // The directions of the picture in the world, with the length 1.
    struct CameraAxes
    {
        glm::vec3 right{1.0f, 0.0f, 0.0f};
        glm::vec3 up{0.0f, 1.0f, 0.0f};
        glm::vec3 forward{0.0f, 0.0f, -1.0f}; // Into the picture
    };

    [[nodiscard]] CameraAxes CalculateAxes(const Camera& camera);

    // The matrix that takes a point of the world to its place in the picture. The aspect ratio is width / height.
    //
    // Depth is reversed: 1 at the near distance and 0 at the far one. Floating-point numbers are the most exact near 0, and
    // perspective is the least exact far away, so the two even out, and distant surfaces do not flicker through each other.
    [[nodiscard]] glm::mat4 CalculateViewProjection(const Camera& camera, float aspectRatio);

    // How far the picture reaches from its middle to the right and up, at a distance of one meter.
    [[nodiscard]] glm::vec2 CalculateReach(const Camera& camera, float aspectRatio);

    // Two numbers that turn the depth of a pixel back into meters in front of the camera: x / (depth + y).
    [[nodiscard]] glm::vec2 CalculateDepthFactors(const Camera& camera);

    // The other way round: the point of the world that is seen at a place of the picture and lies at this height. The place
    // (0, 0) is the middle of the picture, (1, 1) its upper right corner. The camera must be above that height and must not
    // see the horizon.
    [[nodiscard]] glm::vec3 FindPointAtHeight(const Camera& camera, float aspectRatio, const glm::vec2& place, float height);
}
