#include "Renderer/ImageComparison.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <format>

namespace SmallCaliber::Renderer
{
    std::expected<ImageDifference, std::string> CompareImages(const ImageData& first, const ImageData& second)
    {
        if (first.width != second.width || first.height != second.height)
            return std::unexpected(std::format("The sizes are different: {} x {} and {} x {}", first.width, first.height,
                                               second.width, second.height));

        constexpr std::size_t BytesPerPixel = 4;
        constexpr std::size_t ColorCount = 3;
        constexpr int Brightening = 8; // Or nobody would see the small differences

        ImageDifference difference{.picture = first};
        std::uint64_t sum = 0;
        for (std::size_t pixel = 0; pixel < first.pixels.size(); pixel += BytesPerPixel)
        {
            int largestInPixel = 0;
            for (std::size_t color = pixel; color < pixel + ColorCount; ++color)
            {
                const int step =
                    std::abs(std::to_integer<int>(first.pixels[color]) - std::to_integer<int>(second.pixels[color]));
                sum += static_cast<std::uint64_t>(step);
                largestInPixel = std::max(largestInPixel, step);
                difference.picture.pixels[color] = static_cast<std::byte>(std::min(step * Brightening, 255));
            }
            difference.picture.pixels[pixel + ColorCount] = std::byte{255};

            difference.largest = std::max(difference.largest, largestInPixel);
            if (largestInPixel > 0)
                ++difference.changedPixelCount;
            if (largestInPixel >= ImageDifference::VisibleStep)
                ++difference.visiblePixelCount;
        }

        const std::size_t colorCount = first.pixels.size() / BytesPerPixel * ColorCount;
        if (colorCount > 0)
            difference.average = static_cast<double>(sum) / static_cast<double>(colorCount);

        return difference;
    }
}
