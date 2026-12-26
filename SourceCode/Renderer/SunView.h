#pragma once

#include "Renderer/Camera.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // How the sun sees the part of the world that the camera shows. What the sun does not see is in the shadow.
    struct SunView
    {
        // Takes a point of the world to its place in the picture of the sun, the shadow map. Depth is reversed as in
        // CalculateViewProjection(): 1 is the nearest to the sun.
        glm::mat4 viewProjection{1.0f};

        // The sizes of the shadow map and of one of its pixels in the world, and the way from the depth 0 to 1. In meters.
        float width = 0.0f;
        float texelSize = 0.0f;
        float depthRange = 0.0f;
    };

    // The direction to the sun has the length 1 and points up. The shadow map is a square with "mapSize" pixels at a side. The
    // camera must see only the ground and not the horizon.
    //
    // When the camera moves, the view moves by whole pixels of the shadow map. Otherwise the edges of the shadows would
    // flicker.
    [[nodiscard]] SunView CalculateSunView(const Camera& camera, float aspectRatio, const glm::vec3& directionToSun,
                                           int mapSize);
}
