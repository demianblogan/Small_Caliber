#pragma once

#include "Platform/DisplayResolutions.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <limits>
#include <optional>

namespace SmallCaliber::Renderer
{
    // A rectangle of a picture around many things, so that nothing has to be calculated for the pixels outside.
    class ScreenArea
    {
    public:
        struct Rectangle
        {
            glm::ivec2 lowest{0};  // The upper left pixel
            glm::ivec2 highest{0}; // The first pixel that does not belong to it any more

            bool operator==(const Rectangle&) const = default;
        };

        // Makes room for a ball in the world. It may become a little too large, but never too small.
        void Add(const glm::mat4& viewProjection, const glm::vec3& position, float radius);

        // Empty if nothing of it is in the picture.
        [[nodiscard]] std::optional<Rectangle> FindPixels(Platform::WindowSize size) const;

    private:
        // From -1 to 1 in the picture, Y points up.
        glm::vec2 m_lowest{std::numeric_limits<float>::max()};
        glm::vec2 m_highest{std::numeric_limits<float>::lowest()};
    };
}
