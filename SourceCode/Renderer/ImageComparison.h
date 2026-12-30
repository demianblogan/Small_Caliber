#pragma once

#include "Renderer/ImageData.h"

#include <cstddef>
#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // How far two pictures of the same size are from each other. The colors go from 0 to 255; the alpha does not count.
    struct ImageDifference
    {
        // A smaller difference in a pixel is hardly seen.
        static constexpr int VisibleStep = 8;

        int largest = 0;
        double average = 0.0; // Over all colors of all pixels

        std::size_t changedPixelCount = 0;
        std::size_t visiblePixelCount = 0; // Those that differ by VisibleStep or more

        // Black where the pictures are the same, and the brighter, the more they differ.
        ImageData picture;
    };

    // Returns a message if the sizes are different.
    [[nodiscard]] std::expected<ImageDifference, std::string> CompareImages(const ImageData& first, const ImageData& second);
}
