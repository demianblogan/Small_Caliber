#pragma once

#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // What the numbers of a picture mean.
    enum class ColorSpace
    {
        Linear, // Data: directions, roughness
        sRGB,   // Colors as they are stored in files; the alpha is linear even then
    };

    // A picture in ordinary memory, before it goes to the video card. Each pixel is four bytes: red, green, blue, alpha.
    // The rows go from the top to the bottom.
    struct ImageData
    {
        int width = 0;
        int height = 0;
        std::vector<std::byte> pixels;

        [[nodiscard]] bool operator==(const ImageData&) const = default;
    };

    // Reads the content of a PNG file.
    [[nodiscard]] std::expected<ImageData, std::string> DecodeImage(std::span<const std::byte> file);

    // The content of a PNG file with the picture.
    [[nodiscard]] std::expected<std::vector<std::byte>, std::string> EncodeImage(const ImageData& image);

    // The picture and its smaller copies (mip levels), each half as large as the one before, down to a single pixel. From
    // far away the card reads a small copy: otherwise the surface would flicker, and reading would be slow.
    [[nodiscard]] std::vector<ImageData> CreateMipLevels(ImageData image, ColorSpace colorSpace);
}
