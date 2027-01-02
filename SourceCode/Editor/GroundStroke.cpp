#include "Editor/GroundStroke.h"

#include "World/GroundMap.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>

namespace SmallCaliber::Editor
{
    namespace
    {
        constexpr std::size_t BytesPerPixel = 4;

        std::size_t FindPixel(const Renderer::ImageData& image, int x, int y)
        {
            return static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x);
        }

        // The same picture in the middle of a larger black one. Both sizes are even.
        Renderer::ImageData Enlarge(const Renderer::ImageData* image, glm::ivec2 size)
        {
            Renderer::ImageData large{.width = size.x, .height = size.y};
            large.pixels.resize(static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y) * BytesPerPixel);
            if (image == nullptr)
                return large;

            const glm::ivec2 margin = (size - glm::ivec2(image->width, image->height)) / 2;
            for (int row = 0; row < image->height; ++row)
                std::copy_n(image->pixels.begin() + static_cast<std::ptrdiff_t>(FindPixel(*image, 0, row) * BytesPerPixel),
                            static_cast<std::size_t>(image->width) * BytesPerPixel,
                            large.pixels.begin() +
                                static_cast<std::ptrdiff_t>(FindPixel(large, margin.x, margin.y + row) * BytesPerPixel));

            return large;
        }

        float CalculateRoundDistance(glm::vec2 way, glm::vec2 line)
        {
            const float squaredLength = glm::dot(line, line);
            const float share = squaredLength > 0.0f ? glm::clamp(glm::dot(way, line) / squaredLength, 0.0f, 1.0f) : 0.0f;

            return glm::distance(way, line * share);
        }

        // Of a square that is pulled along the line: the larger of the distances along X and Z, where it is the smallest.
        // That is at an end of the line or where one of both distances is 0 or both are equal.
        float CalculateSquareDistance(glm::vec2 way, glm::vec2 line)
        {
            const std::array<glm::vec2, 5> fractions{glm::vec2(way.x, line.x), glm::vec2(way.y, line.y),
                                                     glm::vec2(way.x - way.y, line.x - line.y),
                                                     glm::vec2(way.x + way.y, line.x + line.y), glm::vec2(1.0f, 1.0f)};
            const auto calculateDistance = [&](float share)
            {
                const glm::vec2 rest = glm::abs(way - line * share);

                return std::max(rest.x, rest.y);
            };

            float distance = calculateDistance(0.0f);
            for (const glm::vec2& fraction : fractions)
                if (fraction.y != 0.0f)
                    distance = std::min(distance, calculateDistance(glm::clamp(fraction.x / fraction.y, 0.0f, 1.0f)));

            return distance;
        }
    }

    GroundArea Unite(const GroundArea& first, const GroundArea& second)
    {
        return GroundArea{.lowest = glm::min(first.lowest, second.lowest), .highest = glm::max(first.highest, second.highest)};
    }

    GroundStroke::GroundStroke(const World::PaintedGround& before, glm::vec2 mapSize, const GroundBrush& brush)
        : m_brush(brush)
    {
        glm::ivec2 size = glm::ivec2(glm::ceil(mapSize * World::PaintPixelsPerMeter * 0.5f)) * 2;
        if (before != nullptr)
            size = glm::max(size, glm::ivec2(before->width, before->height));
        m_before = Enlarge(before.get(), size);
        m_image = m_before;
        m_shares.resize(static_cast<std::size_t>(size.x) * static_cast<std::size_t>(size.y));
    }

    GroundArea GroundStroke::Add(glm::vec2 start, glm::vec2 end)
    {
        constexpr float PixelLength = 1.0f / World::PaintPixelsPerMeter;

        // Large hills give the edge its shape, small ones its roughness. Both are in meters.
        constexpr float MaxUnevenness = 1.6f;
        constexpr float MaxUnevenShare = 0.35f; // Of the radius
        constexpr float LargeHillsPerMeter = 0.55f;
        constexpr float SmallHillsPerMeter = 1.7f;
        constexpr float SmallShare = 0.35f;
        const float unevenness = std::min(m_brush.radius * MaxUnevenShare, MaxUnevenness) *
                                 static_cast<float>(m_brush.unevennessInPercent) / 100.0f;

        const float reach = m_brush.radius + unevenness + PixelLength;
        const GroundArea area{.lowest = glm::min(start, end) - reach, .highest = glm::max(start, end) + reach};
        const glm::vec2 size(m_image.width, m_image.height);
        const glm::ivec2 first(
            glm::clamp(glm::floor(area.lowest * World::PaintPixelsPerMeter + size * 0.5f), glm::vec2(0.0f), size));
        const glm::ivec2 last(
            glm::clamp(glm::ceil(area.highest * World::PaintPixelsPerMeter + size * 0.5f), glm::vec2(0.0f), size));

        // Also a hard edge goes over a whole pixel, or one would see steps.
        const float edgeWidth = std::max(m_brush.radius * static_cast<float>(m_brush.softnessInPercent) / 100.0f, PixelLength);
        const auto channel = static_cast<std::size_t>(std::to_underlying(m_brush.material));
        for (int y = first.y; y < last.y; ++y)
            for (int x = first.x; x < last.x; ++x)
            {
                const glm::vec2 place = (glm::vec2(x, y) + 0.5f - size * 0.5f) * PixelLength;
                glm::vec2 way = place - start;
                if (unevenness > 0.0f)
                    way += glm::mix(World::CalculateUnevenness(place, LargeHillsPerMeter),
                                    World::CalculateUnevenness(place, SmallHillsPerMeter), SmallShare) *
                           unevenness;
                const float distance = m_brush.shape == BrushShape::Round ? CalculateRoundDistance(way, end - start)
                                                                          : CalculateSquareDistance(way, end - start);
                const float share = 1.0f - glm::smoothstep(m_brush.radius - edgeWidth, m_brush.radius, distance);
                const std::size_t pixel = FindPixel(m_image, x, y);
                if (share <= m_shares[pixel])
                    continue;

                m_shares[pixel] = share;
                for (std::size_t color = 0; color < BytesPerPixel; ++color)
                {
                    const std::size_t index = pixel * BytesPerPixel + color;
                    const float value = glm::mix(static_cast<float>(std::to_integer<int>(m_before.pixels[index])),
                                                 color == channel ? 255.0f : 0.0f, share);
                    m_image.pixels[index] = static_cast<std::byte>(std::lround(value));
                }
            }

        return area;
    }

    const Renderer::ImageData& GroundStroke::GetImage() const noexcept
    {
        return m_image;
    }
}
