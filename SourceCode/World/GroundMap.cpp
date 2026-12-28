#include "World/GroundMap.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace SmallCaliber::World
{
    namespace
    {
        constexpr float PixelsPerMeter = 8.0f;
        constexpr std::size_t BytesPerPixel = 4;
        constexpr std::size_t Red = 0;
        constexpr std::size_t Green = 1;

        // How far the edges are moved at most.
        constexpr float Unevenness = 0.34f;

        // A number from 0 to 1 that looks random but is always the same for the same corner.
        float CalculateRandomNumber(int x, int y)
        {
            std::uint32_t hash = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u;
            hash = (hash ^ (hash >> 13)) * 1274126177u;
            hash ^= hash >> 16;

            return static_cast<float>(hash & 0xFFFFu) / 65535.0f;
        }

        // Soft random hills from 0 to 1, one for every unit.
        float CalculateNoise(glm::vec2 place)
        {
            const glm::vec2 corner = glm::floor(place);
            const glm::vec2 share = glm::smoothstep(glm::vec2(0.0f), glm::vec2(1.0f), place - corner);
            const int x = static_cast<int>(corner.x);
            const int y = static_cast<int>(corner.y);

            return glm::mix(glm::mix(CalculateRandomNumber(x, y), CalculateRandomNumber(x + 1, y), share.x),
                            glm::mix(CalculateRandomNumber(x, y + 1), CalculateRandomNumber(x + 1, y + 1), share.x), share.y);
        }

        float CalculateDistanceToLine(glm::vec2 place, glm::vec2 start, glm::vec2 end)
        {
            const glm::vec2 line = end - start;
            const float squaredLength = glm::dot(line, line);
            const float share =
                squaredLength > 0.0f ? glm::clamp(glm::dot(place - start, line) / squaredLength, 0.0f, 1.0f) : 0.0f;

            return glm::distance(place, start + line * share);
        }

        // Many short lines that together look like a smooth curve through the points (Catmull-Rom).
        std::vector<glm::vec2> CreateCurve(std::span<const glm::vec2> points)
        {
            constexpr int PartsPerPoint = 12;

            std::vector<glm::vec2> curve{points.front()};
            for (std::size_t index = 0; index + 1 < points.size(); ++index)
            {
                const glm::vec2 start = points[index];
                const glm::vec2 end = points[index + 1];
                const glm::vec2 startDirection = (end - points[index > 0 ? index - 1 : 0]) * 0.5f;
                const glm::vec2 endDirection = (points[std::min(index + 2, points.size() - 1)] - start) * 0.5f;

                for (int part = 1; part <= PartsPerPoint; ++part)
                {
                    const float t = static_cast<float>(part) / static_cast<float>(PartsPerPoint);
                    const float t2 = t * t;
                    const float t3 = t2 * t;
                    curve.push_back((2.0f * t3 - 3.0f * t2 + 1.0f) * start + (t3 - 2.0f * t2 + t) * startDirection +
                                    (3.0f * t2 - 2.0f * t3) * end + (t3 - t2) * endDirection);
                }
            }

            return curve;
        }

        float ReadShare(std::byte value)
        {
            return static_cast<float>(std::to_integer<int>(value)) / 255.0f;
        }

        std::byte StoreShare(float share)
        {
            return static_cast<std::byte>(std::lround(glm::clamp(share, 0.0f, 1.0f) * 255.0f));
        }
    }

    GroundMap::GroundMap(glm::vec2 size)
        : m_size(size)
    {
        assert(size.x > 0.0f && size.y > 0.0f);

        m_image.width = std::max(1, static_cast<int>(std::lround(size.x * PixelsPerMeter)));
        m_image.height = std::max(1, static_cast<int>(std::lround(size.y * PixelsPerMeter)));
        m_image.pixels.resize(static_cast<std::size_t>(m_image.width) * static_cast<std::size_t>(m_image.height) *
                              BytesPerPixel);
    }

    void GroundMap::PaintRoad(std::span<const glm::vec2> points, float width, bool hasGrassStrip)
    {
        constexpr float Softness = 1.1f; // To both sides of the edge
        constexpr float StripWidth = 0.6f;
        constexpr float StripSoftness = 0.3f;
        constexpr float StripStrength = 0.8f;
        assert(points.size() >= 2 && width > 0.0f);

        // The parts of the curve overlap, so first the shortest distance to any of them is looked for.
        std::vector<float> distances(m_image.pixels.size() / BytesPerPixel, std::numeric_limits<float>::max());
        const std::vector<glm::vec2> curve = CreateCurve(points);
        const glm::vec2 reach(width * 0.5f + Softness + Unevenness);
        for (std::size_t index = 0; index + 1 < curve.size(); ++index)
        {
            const glm::vec2 start = curve[index];
            const glm::vec2 end = curve[index + 1];
            VisitPixels(glm::min(start, end) - reach, glm::max(start, end) + reach, [&](std::size_t pixel, glm::vec2 place)
                        { distances[pixel] = std::min(distances[pixel], CalculateDistanceToLine(place, start, end)); });
        }

        for (std::size_t pixel = 0; pixel < distances.size(); ++pixel)
        {
            const float distance = distances[pixel];
            std::byte& earth = m_image.pixels[pixel * BytesPerPixel + Red];
            float share = 1.0f - glm::smoothstep(width * 0.5f - Softness, width * 0.5f + Softness, distance);
            share = std::max(share, ReadShare(earth)); // Roads may cross
            if (hasGrassStrip)
                share *= 1.0f - StripStrength * (1.0f - glm::smoothstep(StripWidth * 0.5f - StripSoftness,
                                                                        StripWidth * 0.5f + StripSoftness, distance));
            earth = StoreShare(share);
        }
    }

    void GroundMap::PaintSand(glm::vec2 center, glm::vec2 radii, float heading)
    {
        constexpr float Softness = 2.0f;
        assert(radii.x > 0.0f && radii.y > 0.0f);

        const glm::vec2 axis(std::cos(heading), std::sin(heading));
        const float smallerRadius = std::min(radii.x, radii.y);
        const glm::vec2 reach(std::max(radii.x, radii.y) * (1.0f + Softness / smallerRadius) + Unevenness);
        VisitPixels(center - reach, center + reach,
                    [&](std::size_t pixel, glm::vec2 place)
                    {
                        const glm::vec2 way = place - center;
                        const glm::vec2 turned(glm::dot(way, axis), way.y * axis.x - way.x * axis.y);
                        // Good enough for an edge that is not smooth anyway.
                        const float distance = (glm::length(turned / radii) - 1.0f) * smallerRadius;

                        std::byte& sand = m_image.pixels[pixel * BytesPerPixel + Green];
                        sand = StoreShare(std::max(ReadShare(sand), 1.0f - glm::smoothstep(-Softness, Softness, distance)));
                    });
    }

    const Renderer::ImageData& GroundMap::GetImage() const noexcept
    {
        return m_image;
    }

    glm::vec2 GroundMap::GetSize() const noexcept
    {
        return m_size;
    }

    GroundShares GroundMap::Read(glm::vec2 place) const
    {
        const glm::vec2 imageSize(m_image.width, m_image.height);
        const glm::ivec2 pixel(glm::clamp((place / m_size + 0.5f) * imageSize, glm::vec2(0.0f), imageSize - 1.0f));
        const std::size_t offset =
            (static_cast<std::size_t>(pixel.y) * static_cast<std::size_t>(m_image.width) + static_cast<std::size_t>(pixel.x)) *
            BytesPerPixel;
        const float sand = ReadShare(m_image.pixels[offset + Green]);

        return GroundShares{.dirt = ReadShare(m_image.pixels[offset + Red]) * (1.0f - sand), .sand = sand};
    }

    void GroundMap::VisitPixels(glm::vec2 lowest, glm::vec2 highest,
                                const std::function<void(std::size_t pixel, glm::vec2 place)>& visit) const
    {
        constexpr float HillsPerMeter = 2.3f;

        const glm::vec2 imageSize(m_image.width, m_image.height);
        const glm::vec2 pixelsPerMeter = imageSize / m_size;
        const glm::ivec2 first(glm::clamp(glm::floor((lowest + m_size * 0.5f) * pixelsPerMeter), glm::vec2(0.0f), imageSize));
        const glm::ivec2 last(glm::clamp(glm::ceil((highest + m_size * 0.5f) * pixelsPerMeter), glm::vec2(0.0f), imageSize));
        for (int y = first.y; y < last.y; ++y)
            for (int x = first.x; x < last.x; ++x)
            {
                const glm::vec2 place = (glm::vec2(x, y) + 0.5f) / pixelsPerMeter - m_size * 0.5f;
                const glm::vec2 noise(CalculateNoise(place * HillsPerMeter), CalculateNoise(place * HillsPerMeter + 40.0f));
                visit(static_cast<std::size_t>(y) * static_cast<std::size_t>(m_image.width) + static_cast<std::size_t>(x),
                      place + (noise * 2.0f - 1.0f) * Unevenness);
            }
    }
}
