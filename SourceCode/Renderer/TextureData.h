#pragma once

#include "Renderer/ImageData.h"

#include <cstddef>
#include <expected>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace SmallCaliber::Renderer
{
    // How the pixels of a texture are stored. The compressed formats keep blocks of 4 x 4 pixels in 16 bytes, which the card
    // unpacks while it reads them.
    enum class TextureFormat
    {
        RGBA, // Four bytes for every pixel, as in ImageData
        BC5,  // Red and green, each as exact as possible: for normals
        BC7,  // All four channels
    };

    // One mip level.
    struct TextureLevel
    {
        int width = 0;
        int height = 0;
        std::vector<std::byte> bytes;
    };

    // A texture in ordinary memory, ready for the video card. The levels start with the largest one.
    struct TextureData
    {
        TextureFormat format = TextureFormat::RGBA;
        std::vector<TextureLevel> levels;
    };

    // How the rows of a level lie in its bytes. A row of a compressed texture is a row of blocks.
    struct TextureLayout
    {
        std::size_t bytesPerRow;
        std::size_t rowCount;
    };

    [[nodiscard]] TextureLayout CalculateTextureLayout(TextureFormat format, int width, int height) noexcept;

    // An uncompressed texture with all its mip levels.
    [[nodiscard]] TextureData CreateTextureData(ImageData image, ColorSpace colorSpace);

    // Whether the content of a file begins like a DDS file.
    [[nodiscard]] bool IsDDS(std::span<const std::byte> file) noexcept;

    // Reads the content of a DDS file that Tools/AssetCompressor has made: BC5 or BC7 with all mip levels.
    [[nodiscard]] std::expected<TextureData, std::string> ParseDDS(std::span<const std::byte> file);

    // The same for a file on the disk. A message names it.
    [[nodiscard]] std::expected<TextureData, std::string> LoadDDS(const std::filesystem::path& path);
}
