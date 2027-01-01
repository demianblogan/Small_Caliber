#include "Renderer/FlameNoise.h"

#include "Renderer/ImageData.h"

#include <cstddef>
#include <random>
#include <utility>
#include <vector>

namespace SmallCaliber::Renderer
{
    TextureData CreateFlameNoise()
    {
        // The same numbers are in Flame.hlsli.
        constexpr std::size_t Side = 256;
        constexpr std::size_t LayerColumns = 37;
        constexpr std::size_t LayerRows = 17;

        constexpr std::size_t BytesPerPixel = 4;

        std::mt19937 generator(7); // Always the same fire
        std::vector<std::byte> numbers(Side * Side);
        for (std::byte& number : numbers)
            number = static_cast<std::byte>(generator() & 0xFF);

        ImageData image{.width = static_cast<int>(Side), .height = static_cast<int>(Side), .pixels = {}};
        image.pixels.resize(Side * Side * BytesPerPixel);
        for (std::size_t row = 0; row < Side; ++row)
        {
            for (std::size_t column = 0; column < Side; ++column)
            {
                const std::size_t pixel = (row * Side + column) * BytesPerPixel;
                image.pixels[pixel] = numbers[row * Side + column];
                image.pixels[pixel + 1] = numbers[(row + LayerRows) % Side * Side + (column + LayerColumns) % Side];
            }
        }

        return CreateTextureData(std::move(image), ColorSpace::Linear);
    }
}
