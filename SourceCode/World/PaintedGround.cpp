#include "World/PaintedGround.h"

#include <glm/common.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <utility>

namespace SmallCaliber::World
{
    namespace
    {
        constexpr std::size_t BytesPerPixel = 4;

        std::size_t FindPixel(const Renderer::ImageData& image, int x, int y)
        {
            return (static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)) *
                   BytesPerPixel;
        }
    }

    PaintedGround CreatePaintedGround(const Renderer::ImageData& image)
    {
        assert(image.width % 2 == 0 && image.height % 2 == 0);

        // From the middle to the farthest painted pixel.
        glm::ivec2 reach(0);
        const glm::ivec2 middle(image.width / 2, image.height / 2);
        for (int y = 0; y < image.height; ++y)
            for (int x = 0; x < image.width; ++x)
            {
                const auto pixel = image.pixels.begin() + static_cast<std::ptrdiff_t>(FindPixel(image, x, y));
                if (std::any_of(pixel, pixel + BytesPerPixel, [](std::byte share) { return share != std::byte{0}; }))
                    reach = glm::max(reach, glm::max(middle - glm::ivec2(x, y), glm::ivec2(x, y) + 1 - middle));
            }
        if (reach.x == 0)
            return nullptr;

        Renderer::ImageData cut{.width = reach.x * 2, .height = reach.y * 2};
        cut.pixels.reserve(static_cast<std::size_t>(cut.width) * static_cast<std::size_t>(cut.height) * BytesPerPixel);
        for (int y = middle.y - reach.y; y < middle.y + reach.y; ++y)
        {
            const auto row = image.pixels.begin() + static_cast<std::ptrdiff_t>(FindPixel(image, middle.x - reach.x, y));
            cut.pixels.insert(cut.pixels.end(), row, row + static_cast<std::ptrdiff_t>(cut.width) * BytesPerPixel);
        }

        return std::make_shared<const Renderer::ImageData>(std::move(cut));
    }

    Renderer::ImageData InvertStubble(Renderer::ImageData image)
    {
        for (std::size_t alpha = BytesPerPixel - 1; alpha < image.pixels.size(); alpha += BytesPerPixel)
            image.pixels[alpha] = ~image.pixels[alpha];

        return image;
    }

    PaintShares ReadPaint(const Renderer::ImageData& image, glm::vec2 place)
    {
        const auto readPixel = [&image](int x, int y)
        {
            if (x < 0 || y < 0 || x >= image.width || y >= image.height)
                return glm::vec4(0.0f);

            const std::byte* pixel = &image.pixels[FindPixel(image, x, y)];

            return glm::vec4(std::to_integer<int>(pixel[0]), std::to_integer<int>(pixel[1]), std::to_integer<int>(pixel[2]),
                             std::to_integer<int>(pixel[3])) /
                   255.0f;
        };

        // Between the middles of four pixels.
        // The size comes last, so that a larger picture of the same gives exactly the
        // same numbers.
        const glm::vec2 pixel = place * PaintPixelsPerMeter - 0.5f;
        const glm::vec2 corner = glm::floor(pixel);
        const glm::vec2 share = pixel - corner;
        const glm::ivec2 first = glm::ivec2(corner) + glm::ivec2(image.width, image.height) / 2;
        const glm::vec4 color =
            glm::mix(glm::mix(readPixel(first.x, first.y), readPixel(first.x + 1, first.y), share.x),
                     glm::mix(readPixel(first.x, first.y + 1), readPixel(first.x + 1, first.y + 1), share.x), share.y);

        return PaintShares{.dirt = color.r, .sand = color.g, .meadow = color.b, .stubble = color.a};
    }
}
