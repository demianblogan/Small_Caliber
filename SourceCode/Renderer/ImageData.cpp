#include "Renderer/ImageData.h"

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#include <stb_image.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <format>
#include <memory>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr std::size_t ChannelCount = 4;
        constexpr std::size_t AlphaChannel = 3;

        // Enough steps to find the nearest of the 256 sRGB values also among the darkest ones, which lie close together.
        constexpr std::size_t LinearSteps = 16'384;

        // Calculating a power for every pixel would take seconds, so all results are prepared once.
        struct ConversionTables
        {
            std::array<float, 256> toLinear{};
            std::array<std::byte, LinearSteps + 1> toSRGB{};

            ConversionTables()
            {
                for (std::size_t index = 0; index < toLinear.size(); ++index)
                {
                    const float value = static_cast<float>(index) / 255.0f;
                    toLinear[index] = value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
                }

                for (std::size_t index = 0; index < toSRGB.size(); ++index)
                {
                    const float value = static_cast<float>(index) / static_cast<float>(LinearSteps);
                    const float encoded =
                        value <= 0.0031308f ? value * 12.92f : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
                    toSRGB[index] = static_cast<std::byte>(std::lround(encoded * 255.0f));
                }
            }
        };

        // Every pixel is the average of the four that it replaces. Light adds up in linear numbers, so colors are averaged
        // in them: otherwise a pattern of black and white would get darker with the distance.
        ImageData HalveImage(const ImageData& image, ColorSpace colorSpace)
        {
            static const ConversionTables tables;

            ImageData half{.width = std::max(image.width / 2, 1), .height = std::max(image.height / 2, 1)};
            half.pixels.resize(static_cast<std::size_t>(half.width) * static_cast<std::size_t>(half.height) * ChannelCount);

            const auto sourceWidth = static_cast<std::size_t>(image.width);
            const auto sourceHeight = static_cast<std::size_t>(image.height);
            const std::byte* source = image.pixels.data();
            std::byte* target = half.pixels.data();
            for (std::size_t y = 0; y < static_cast<std::size_t>(half.height); ++y)
                for (std::size_t x = 0; x < static_cast<std::size_t>(half.width); ++x)
                {
                    // A picture that is one pixel wide or high has no second column or row.
                    const std::size_t left = x * 2;
                    const std::size_t right = std::min(left + 1, sourceWidth - 1);
                    const std::size_t upperRow = y * 2 * sourceWidth;
                    const std::size_t lowerRow = std::min(y * 2 + 1, sourceHeight - 1) * sourceWidth;
                    const std::array corners{
                        source + (upperRow + left) * ChannelCount, source + (upperRow + right) * ChannelCount,
                        source + (lowerRow + left) * ChannelCount, source + (lowerRow + right) * ChannelCount};

                    for (std::size_t channel = 0; channel < ChannelCount; ++channel)
                    {
                        if (colorSpace == ColorSpace::sRGB && channel != AlphaChannel)
                        {
                            float sum = 0.0f;
                            for (const std::byte* corner : corners)
                                sum += tables.toLinear[std::to_integer<std::size_t>(corner[channel])];

                            const float average = sum * 0.25f * static_cast<float>(LinearSteps);
                            *target++ = tables.toSRGB[static_cast<std::size_t>(average + 0.5f)];
                        }
                        else
                        {
                            unsigned int sum = 2; // Rounds to the nearest
                            for (const std::byte* corner : corners)
                                sum += std::to_integer<unsigned int>(corner[channel]);

                            *target++ = static_cast<std::byte>(sum / 4);
                        }
                    }
                }

            return half;
        }
    }

    std::expected<ImageData, std::string> DecodeImage(std::span<const std::byte> file)
    {
        ImageData image;
        const std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
            stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(file.data()), static_cast<int>(file.size()), &image.width,
                                  &image.height, nullptr, STBI_rgb_alpha),
            &stbi_image_free);
        if (pixels == nullptr)
            return std::unexpected(std::format("The picture could not be read: {}", stbi_failure_reason()));

        const auto* first = reinterpret_cast<const std::byte*>(pixels.get());
        image.pixels.assign(first, first + static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) *
                                               ChannelCount);

        return image;
    }

    std::expected<std::vector<std::byte>, std::string> EncodeImage(const ImageData& image)
    {
        // The library gives the file out in pieces.
        std::vector<std::byte> file;
        const auto addPiece = [](void* context, void* data, int size)
        {
            const auto* first = static_cast<const std::byte*>(data);
            static_cast<std::vector<std::byte>*>(context)->append_range(std::span(first, static_cast<std::size_t>(size)));
        };

        constexpr int Channels = static_cast<int>(ChannelCount);
        if (stbi_write_png_to_func(addPiece, &file, image.width, image.height, Channels, image.pixels.data(),
                                   image.width * Channels) == 0)
            return std::unexpected("The picture could not be written as PNG");

        return file;
    }

    std::vector<ImageData> CreateMipLevels(ImageData image, ColorSpace colorSpace)
    {
        assert(image.width > 0 && image.height > 0);

        std::vector<ImageData> levels;
        levels.push_back(std::move(image));
        while (levels.back().width > 1 || levels.back().height > 1)
            levels.push_back(HalveImage(levels.back(), colorSpace));

        return levels;
    }
}
