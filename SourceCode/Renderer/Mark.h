#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace SmallCaliber::Renderer
{
    // A flat figure that hangs in the world and is seen through everything, such as a part of the aim. It has smooth edges at
    // any size. It is drawn after the scene, in the full size of the picture and without light.
    //
    // Goes to the video card as it is: Mark.hlsl has a twin with the same fields.
    struct Mark
    {
        glm::vec3 position{0.0f}; // Of the middle

        // 0 for a filled rectangle. Otherwise the mark is a ring inside the rectangle, and this is the width of its line; with
        // the radius as the width it is a filled circle.
        float ringWidth = 0.0f;

        // The sides of the figure as the camera sees them, at a right angle to each other, with the length 1.
        glm::vec3 right{1.0f, 0.0f, 0.0f};
        float halfWidth = 0.5f; // In meters, for a ring the radius
        glm::vec3 up{0.0f, 0.0f, -1.0f};
        float halfHeight = 0.5f;

        // As on the screen (sRGB) and not in linear numbers. The last number is the opacity.
        glm::vec4 color{1.0f};

        // The opacity at the upper side as a part of the one above: 0 lets the mark fade out from the lower side to the upper.
        float endOpacity = 1.0f;
    };
}
