#pragma once

#include "Renderer/ImageData.h"

#include <glm/vec2.hpp>

#include <memory>

namespace SmallCaliber::World
{
    // What a designer has painted on the ground by hand, as a picture seen from above. Its middle lies at the origin, so it
    // stays in its place when the level becomes larger or smaller, and the first row lies at the smallest Z. Red is earth,
    // green is sand, blue is meadow and alpha is stubble: a field after the harvest. Where all of them are 0, the ground is
    // as it would be without the picture. In the file alpha is the other way round, so that an ordinary picture has no
    // stubble.
    constexpr float PaintPixelsPerMeter = 4.0f;

    // Never changed after it was made, so all states of a level in the editor share one. Null if nothing is painted.
    using PaintedGround = std::shared_ptr<const Renderer::ImageData>;

    // How much of everything is painted at a place, each from 0 to 1.
    struct PaintShares
    {
        float dirt = 0.0f;
        float sand = 0.0f;
        float meadow = 0.0f;
        float stubble = 0.0f;
    };

    // Cuts off the black edges, evenly on both sides, so that the middle stays where it is. Two pictures that look the same
    // on the ground are equal then. The width and the height have to be even.
    [[nodiscard]] PaintedGround CreatePaintedGround(const Renderer::ImageData& image);

    // Changes the alpha of a picture from the file to the one in the memory, and back.
    [[nodiscard]] Renderer::ImageData InvertStubble(Renderer::ImageData image);

    [[nodiscard]] PaintShares ReadPaint(const Renderer::ImageData& image, glm::vec2 place);
}
