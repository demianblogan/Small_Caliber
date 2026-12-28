#include "Renderer/TextureData.h"

#include "Core/Files/BinaryFile.h"
#include "Core/Files/Path.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <format>
#include <optional>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // A DDS file is these numbers and then the levels, one after the other. The names are those of Microsoft's
        // description of the format, and only what we need has a name.
        struct DDSHeader
        {
            std::array<char, 4> magic;
            std::uint32_t size;
            std::uint32_t flags;
            std::uint32_t height;
            std::uint32_t width;
            std::uint32_t pitch;
            std::uint32_t depth;
            std::uint32_t mipMapCount;
            std::array<std::uint32_t, 13> reserved; // Also the size and the flags of the pixel format
            std::array<char, 4> fourCC;
            std::array<std::uint32_t, 10> oldFormat; // How the pixels were described before DXGI

            // The second header, which follows if fourCC is "DX10"
            std::uint32_t dxgiFormat;
            std::uint32_t resourceDimension;
            std::uint32_t miscFlag;
            std::uint32_t arraySize;
            std::uint32_t miscFlags2;
        };

        static_assert(sizeof(DDSHeader) == 148);

        constexpr std::array Magic{'D', 'D', 'S', ' '};
        constexpr std::array NewFormat{'D', 'X', '1', '0'};

        // Values of DXGI_FORMAT. Whether the numbers are sRGB is known to the one who uses the texture.
        constexpr std::uint32_t FormatBC5 = 83;
        constexpr std::uint32_t FormatBC7 = 98;
        constexpr std::uint32_t FormatBC7sRGB = 99;

        // The largest texture of Direct3D 12.
        constexpr std::uint32_t MaximumSize = 16'384;

        std::optional<TextureFormat> FindFormat(std::uint32_t dxgiFormat) noexcept
        {
            switch (dxgiFormat)
            {
                case FormatBC5:
                    return TextureFormat::BC5;
                case FormatBC7:
                case FormatBC7sRGB:
                    return TextureFormat::BC7;
                default:
                    return std::nullopt;
            }
        }
    }

    TextureLayout CalculateTextureLayout(TextureFormat format, int width, int height) noexcept
    {
        const auto columns = static_cast<std::size_t>(width);
        const auto rows = static_cast<std::size_t>(height);
        if (format == TextureFormat::RGBA)
            return TextureLayout{.bytesPerRow = columns * 4, .rowCount = rows};

        // A level smaller than a block still takes a whole one.
        constexpr std::size_t BlockSize = 4;
        constexpr std::size_t BytesPerBlock = 16;

        return TextureLayout{
            .bytesPerRow = (columns + BlockSize - 1) / BlockSize * BytesPerBlock,
            .rowCount = (rows + BlockSize - 1) / BlockSize,
        };
    }

    TextureData CreateTextureData(ImageData image, ColorSpace colorSpace)
    {
        TextureData texture{.format = TextureFormat::RGBA, .levels = {}};
        for (ImageData& level : CreateMipLevels(std::move(image), colorSpace))
            texture.levels.push_back(
                TextureLevel{.width = level.width, .height = level.height, .bytes = std::move(level.pixels)});

        return texture;
    }

    bool IsDDS(std::span<const std::byte> file) noexcept
    {
        return file.size() >= Magic.size() && std::memcmp(file.data(), Magic.data(), Magic.size()) == 0;
    }

    std::expected<TextureData, std::string> ParseDDS(std::span<const std::byte> file)
    {
        if (!IsDDS(file) || file.size() < sizeof(DDSHeader))
            return std::unexpected("This is not a DDS file");

        DDSHeader header;
        std::memcpy(&header, file.data(), sizeof(header));
        const std::optional<TextureFormat> format = header.fourCC == NewFormat ? FindFormat(header.dxgiFormat) : std::nullopt;
        if (!format.has_value())
            return std::unexpected("The DDS file is neither BC5 nor BC7");

        // Direct3D wants whole blocks in the largest level.
        const std::uint32_t largestSide = std::max(header.width, header.height);
        if (header.width == 0 || header.height == 0 || header.width % 4 != 0 || header.height % 4 != 0 ||
            largestSide > MaximumSize)
            return std::unexpected("The size of the DDS file is not possible");

        const int levelCount = std::bit_width(largestSide);
        if (header.mipMapCount != static_cast<std::uint32_t>(levelCount))
            return std::unexpected("The DDS file does not have all mip levels");

        TextureData texture{.format = *format, .levels = {}};
        std::span<const std::byte> rest = file.subspan(sizeof(DDSHeader));
        for (int level = 0; level < levelCount; ++level)
        {
            const int width = std::max(static_cast<int>(header.width) >> level, 1);
            const int height = std::max(static_cast<int>(header.height) >> level, 1);
            const TextureLayout layout = CalculateTextureLayout(*format, width, height);
            const std::size_t size = layout.bytesPerRow * layout.rowCount;
            if (rest.size() < size)
                return std::unexpected("The DDS file ends too early");

            texture.levels.push_back(
                TextureLevel{.width = width, .height = height, .bytes = std::vector(rest.begin(), rest.begin() + size)});
            rest = rest.subspan(size);
        }

        return texture;
    }

    std::expected<TextureData, std::string> LoadDDS(const std::filesystem::path& path)
    {
        const std::expected<std::vector<std::byte>, std::string> file = Core::ReadBinaryFile(path);
        if (!file.has_value())
            return std::unexpected(file.error());

        std::expected<TextureData, std::string> texture = ParseDDS(*file);
        if (!texture.has_value())
            return std::unexpected(std::format("{}: {}", Core::ConvertToUTF8(path), texture.error()));

        return texture;
    }
}
