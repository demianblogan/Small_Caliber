#include "World/GroundMap.h"

#include "Renderer/GroundData.h"
#include "World/PaintedGround.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <execution>
#include <limits>
#include <numeric>
#include <utility>
#include <vector>

namespace SmallCaliber::World
{
    namespace
    {
        constexpr float PixelsPerMeter = 8.0f;
        constexpr std::size_t BytesPerPixel = 4;
        constexpr std::size_t Red = 0;
        constexpr std::size_t Green = 1;
        constexpr std::size_t Blue = 2;
        constexpr std::size_t Alpha = 3;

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

        // Points along the brook at equal distances. The curve is the one of CreateCurve().
        std::vector<Renderer::WaterPoint> CreateWaterPoints(const std::vector<glm::vec2>& curve)
        {
            constexpr float Step = 0.5f; // In meters

            std::vector<glm::vec2> places{curve.front()};
            float rest = Step; // Up to the next point
            for (std::size_t index = 0; index + 1 < curve.size(); ++index)
            {
                const float length = glm::distance(curve[index], curve[index + 1]);
                float way = rest;
                for (; way <= length; way += Step)
                    places.push_back(glm::mix(curve[index], curve[index + 1], way / length));
                rest = way - length;
            }

            std::vector<Renderer::WaterPoint> points;
            for (std::size_t index = 0; index < places.size(); ++index)
            {
                const glm::vec2 direction =
                    glm::normalize(places[std::min(index + 1, places.size() - 1)] - places[index > 0 ? index - 1 : 0]);
                points.push_back(Renderer::WaterPoint{.place = places[index],
                                                      .across = glm::vec2(-direction.y, direction.x),
                                                      .distance = static_cast<float>(index) * Step});
            }

            return points;
        }

        // 1 in the middle of a ford, 0 far away from all of them.
        float CalculateFordShare(glm::vec2 place, std::span<const glm::vec2> fords)
        {
            constexpr float Length = 2.3f; // In meters

            float share = 0.0f;
            for (const glm::vec2& ford : fords)
                share = std::max(share, std::exp(-glm::dot(place - ford, place - ford) / (Length * Length)));

            return share;
        }

        // In the axes of the bridge: along it and across it.
        bool IsOnBridge(const Bridge& bridge, glm::vec2 place)
        {
            const glm::vec2 way = glm::abs(FindPlaceOnBridge(bridge, place));

            return way.x <= bridge.length * 0.5f && way.y <= bridge.width * 0.5f;
        }

        glm::ivec2 CalculateImageSize(glm::vec2 size)
        {
            return glm::max(glm::ivec2(glm::round(size * PixelsPerMeter)), glm::ivec2(1));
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

    glm::vec2 CalculateUnevenness(glm::vec2 place, float hillsPerMeter)
    {
        constexpr float OtherPart = 40.0f; // Of the same hills

        const glm::vec2 noise(CalculateNoise(place * hillsPerMeter), CalculateNoise(place * hillsPerMeter + OtherPart));

        return noise * 2.0f - 1.0f;
    }

    glm::vec2 FindPlaceOnBridge(const Bridge& bridge, glm::vec2 place)
    {
        const glm::vec2 way = place - bridge.place;
        const float cosine = std::cos(bridge.heading);
        const float sine = std::sin(bridge.heading);

        return glm::vec2(way.x * cosine - way.y * sine, way.x * sine + way.y * cosine);
    }

    std::optional<GroundMap> GroundMap::CreatePart(glm::vec2 lowest, glm::vec2 highest) const
    {
        assert(!IsPart());

        // The place of a pixel is moved before anything is painted there.
        const glm::vec2 pixelsPerMeter = glm::vec2(m_wholeSize) / m_size;
        const glm::ivec2 first(glm::floor((lowest - RoughEdge.distance + m_size * 0.5f) * pixelsPerMeter / float(PartStep)));
        const glm::ivec2 last(glm::ceil((highest + RoughEdge.distance + m_size * 0.5f) * pixelsPerMeter / float(PartStep)));
        const glm::ivec2 firstPixel = glm::max(first * PartStep, glm::ivec2(0));
        const glm::ivec2 pixelCount = glm::min(last * PartStep, m_wholeSize) - firstPixel;
        if (pixelCount.x <= 0 || pixelCount.y <= 0)
            return std::nullopt;

        return GroundMap(m_size, m_wholeSize, firstPixel, pixelCount);
    }

    void GroundMap::Replace(const GroundMap& part)
    {
        assert(!IsPart() && part.m_wholeSize == m_wholeSize);

        const std::size_t rowLength = static_cast<std::size_t>(part.m_image.width) * BytesPerPixel;
        for (int row = 0; row < part.m_image.height; ++row)
        {
            const std::size_t target =
                (static_cast<std::size_t>(part.m_firstPixel.y + row) * static_cast<std::size_t>(m_image.width) +
                 static_cast<std::size_t>(part.m_firstPixel.x)) *
                BytesPerPixel;
            std::ranges::copy(std::span(part.m_image.pixels).subspan(static_cast<std::size_t>(row) * rowLength, rowLength),
                              m_image.pixels.begin() + static_cast<std::ptrdiff_t>(target));
        }
    }

    glm::ivec2 GroundMap::GetFirstPixel() const noexcept
    {
        return m_firstPixel;
    }

    bool GroundMap::IsPart() const noexcept
    {
        return m_wholeSize != glm::ivec2(m_image.width, m_image.height);
    }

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

    GroundMap::GroundMap(glm::vec2 size)
        : GroundMap(size, CalculateImageSize(size), glm::ivec2(0), CalculateImageSize(size))
    {}

    GroundMap::GroundMap(glm::vec2 size, glm::ivec2 wholeSize, glm::ivec2 firstPixel, glm::ivec2 pixelCount)
        : m_size(size)
        , m_wholeSize(wholeSize)
        , m_firstPixel(firstPixel)
        , m_image{.width = pixelCount.x, .height = pixelCount.y}
    {
        assert(size.x > 0.0f && size.y > 0.0f && pixelCount.x > 0 && pixelCount.y > 0);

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
        const glm::vec2 reach(width * 0.5f + Softness + RoughEdge.distance);
        for (std::size_t index = 0; index + 1 < curve.size(); ++index)
        {
            const glm::vec2 start = curve[index];
            const glm::vec2 end = curve[index + 1];
            VisitPixels(glm::min(start, end) - reach, glm::max(start, end) + reach, RoughEdge,
                        [&](std::size_t pixel, glm::vec2 place)
                        { distances[pixel] = std::min(distances[pixel], CalculateDistanceToLine(place, start, end)); });
        }

        for (std::size_t pixel = 0; pixel < distances.size(); ++pixel)
        {
            const float distance = distances[pixel];
            std::byte& earth = m_image.pixels[pixel * BytesPerPixel + Red];
            float share = 1.0f - glm::smoothstep(width * 0.5f - Softness, width * 0.5f + Softness, distance);
            std::byte& sand = m_image.pixels[pixel * BytesPerPixel + Green];
            sand = StoreShare(ReadShare(sand) * (1.0f - share));
            share = std::max(share, ReadShare(earth)); // Roads may cross
            if (hasGrassStrip)
                share *= 1.0f - StripStrength * (1.0f - glm::smoothstep(StripWidth * 0.5f - StripSoftness,
                                                                        StripWidth * 0.5f + StripSoftness, distance));
            earth = StoreShare(share);
        }
    }

    void GroundMap::PaintDirt(glm::vec2 center, glm::vec2 radii, float heading)
    {
        PaintEllipse(Red, center, radii, heading);
    }

    void GroundMap::PaintSand(glm::vec2 center, glm::vec2 radii, float heading)
    {
        PaintEllipse(Green, center, radii, heading);
    }

    void GroundMap::PaintEllipse(std::size_t channel, glm::vec2 center, glm::vec2 radii, float heading)
    {
        constexpr float Softness = 2.0f;
        assert(radii.x > 0.0f && radii.y > 0.0f);

        const glm::vec2 axis(std::cos(heading), std::sin(heading));
        const float smallerRadius = std::min(radii.x, radii.y);
        const glm::vec2 reach(std::max(radii.x, radii.y) * (1.0f + Softness / smallerRadius) + RoughEdge.distance);
        VisitPixels(center - reach, center + reach, RoughEdge,
                    [&](std::size_t pixel, glm::vec2 place)
                    {
                        const glm::vec2 way = place - center;
                        const glm::vec2 turned(glm::dot(way, axis), way.y * axis.x - way.x * axis.y);
                        // Good enough for an edge that is not smooth anyway.
                        const float distance = (glm::length(turned / radii) - 1.0f) * smallerRadius;

                        std::byte& share = m_image.pixels[pixel * BytesPerPixel + channel];
                        share = StoreShare(std::max(ReadShare(share), 1.0f - glm::smoothstep(-Softness, Softness, distance)));
                    });
    }

    void GroundMap::Paint(const Renderer::ImageData& paint)
    {
        const glm::vec2 reach =
            glm::vec2(paint.width, paint.height) * (0.5f / PaintPixelsPerMeter) + 1.0f / PaintPixelsPerMeter;
        VisitPixels(-reach, reach, SmoothEdge,
                    [&](std::size_t pixel, glm::vec2 place)
                    {
                        const PaintShares painted = ReadPaint(paint, place);
                        const float rest =
                            std::max(1.0f - painted.dirt - painted.sand - painted.meadow - painted.stubble, 0.0f);
                        std::byte& earth = m_image.pixels[pixel * BytesPerPixel + Red];
                        std::byte& sand = m_image.pixels[pixel * BytesPerPixel + Green];
                        std::byte& field = m_image.pixels[pixel * BytesPerPixel + Alpha];
                        const float stubble = ReadShare(field) * (1.0f - std::max(ReadShare(earth), ReadShare(sand)));
                        earth = StoreShare(ReadShare(earth) * rest + painted.dirt);
                        sand = StoreShare(ReadShare(sand) * rest + painted.sand);

                        // Of the meadow that is left, so a field does not turn green at the edge of earth.
                        const float meadow = 1.0f - std::max(ReadShare(earth), ReadShare(sand));
                        field = StoreShare(meadow > 0.0f ? std::min((stubble * rest + painted.stubble) / meadow, 1.0f) : 0.0f);
                    });
    }

    void GroundMap::DigBrook(std::span<const glm::vec2> points, float width, std::span<const glm::vec2> fords)
    {
        Dig(points, width, fords, Bed{.depth = 0.35f, .bankInside = 0.55f, .speed = 0.75f});
    }

    void GroundMap::DigRiver(std::span<const glm::vec2> points, float width)
    {
        m_deepStreams.push_back(m_streams.size());
        Dig(points, width, {}, Bed{.depth = 1.2f, .bankInside = 1.6f, .speed = 1.0f});
    }

    void GroundMap::AddBridge(const Bridge& bridge)
    {
        constexpr float EarthMargin = 0.4f; // Around the bridge

        m_bridges.push_back(bridge);

        Bridge covered = bridge;
        covered.length += EarthMargin * 2.0f;
        covered.width += EarthMargin * 2.0f;
        const glm::vec2 reach(glm::length(glm::vec2(covered.length, covered.width)) * 0.5f + RoughEdge.distance);
        VisitPixels(bridge.place - reach, bridge.place + reach, RoughEdge,
                    [&](std::size_t pixel, glm::vec2 place)
                    {
                        if (World::IsOnBridge(covered, place))
                            m_image.pixels[pixel * BytesPerPixel + Red] = StoreShare(1.0f);
                    });
    }

    void GroundMap::Dig(std::span<const glm::vec2> points, float width, std::span<const glm::vec2> fords, const Bed& bed)
    {
        constexpr float FordDepth = 0.30f;
        constexpr float FordWidening = 0.35f; // To each side. The same number is in Water.hlsl

        // From the edge of the water, on average.
        constexpr float BankOutside = 0.35f;
        constexpr float EarthWidth = 1.0f;
        constexpr float EarthSoftness = 0.5f;
        assert(points.size() >= 2 && width > 0.0f);

        // The parts of the curve overlap, so first the shortest distance to any of them is looked for.
        struct Pixel
        {
            float distance = std::numeric_limits<float>::max();
            float ford = 0.0f;
        };

        std::vector<Pixel> pixels(m_image.pixels.size() / BytesPerPixel);
        const std::vector<glm::vec2> curve = CreateCurve(points);
        const glm::vec2 reach(width * 0.5f + FordWidening + EarthWidth + EarthSoftness + WashedEdge.distance);
        for (std::size_t index = 0; index + 1 < curve.size(); ++index)
        {
            const glm::vec2 start = curve[index];
            const glm::vec2 end = curve[index + 1];
            VisitPixels(glm::min(start, end) - reach, glm::max(start, end) + reach, WashedEdge,
                        [&](std::size_t pixel, glm::vec2 place)
                        {
                            const float distance = CalculateDistanceToLine(place, start, end);
                            if (distance < pixels[pixel].distance)
                                pixels[pixel] = Pixel{.distance = distance, .ford = CalculateFordShare(place, fords)};
                        });
        }

        for (std::size_t index = 0; index < pixels.size(); ++index)
        {
            const Pixel& pixel = pixels[index];
            const float edge = width * 0.5f + FordWidening * pixel.ford;
            if (pixel.distance > edge + EarthWidth + EarthSoftness)
                continue;

            const std::span<std::byte> amounts = std::span(m_image.pixels).subspan(index * BytesPerPixel, BytesPerPixel);
            const float earth =
                1.0f - glm::smoothstep(edge + EarthWidth - EarthSoftness, edge + EarthWidth + EarthSoftness, pixel.distance);
            amounts[Red] = StoreShare(std::max(ReadShare(amounts[Red]), earth));
            amounts[Green] =
                StoreShare(ReadShare(amounts[Green]) * glm::smoothstep(edge - BankOutside, edge + EarthWidth, pixel.distance));

            const float dugOut = 1.0f - glm::smoothstep(edge - bed.bankInside, edge + BankOutside, pixel.distance);
            const float depth = glm::mix(bed.depth, FordDepth, pixel.ford) * dugOut / Renderer::MaxGroundDepth;
            amounts[Blue] = StoreShare(std::max(ReadShare(amounts[Blue]), depth));
        }

        Renderer::WaterStream stream{
            .points = CreateWaterPoints(curve), .stones = {}, .halfWidth = width * 0.5f, .speed = bed.speed};
        for (Renderer::WaterPoint& point : stream.points)
            point.ford = CalculateFordShare(point.place, fords);
        m_streams.push_back(std::move(stream));
    }

    void GroundMap::AddWaterStone(glm::vec2 place, float radius)
    {
        if (IsPart() || ReadHeight(place) >= Renderer::WaterHeight)
            return;

        const auto findDistance = [&place](const Renderer::WaterStream& stream)
        {
            float distance = std::numeric_limits<float>::max();
            for (const Renderer::WaterPoint& point : stream.points)
                distance = std::min(distance, glm::distance(point.place, place));

            return distance;
        };
        std::ranges::min_element(m_streams, {}, findDistance)
            ->stones.push_back(Renderer::WaterStone{.place = place, .radius = radius});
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

        const float dirt = ReadShare(m_image.pixels[offset + Red]) * (1.0f - sand);
        const float stubble = ReadShare(m_image.pixels[offset + Alpha]) * (1.0f - sand - dirt);

        return GroundShares{.dirt = dirt, .sand = sand, .stubble = stubble};
    }

    float GroundMap::ReadHeight(glm::vec2 place) const
    {
        // Between the middles of four pixels, as the video card does it.
        const glm::vec2 last = glm::vec2(m_image.width, m_image.height) - 1.0f;
        const glm::vec2 pixel =
            glm::clamp((place / m_size + 0.5f) * glm::vec2(m_image.width, m_image.height) - 0.5f, glm::vec2(0.0f), last);
        const glm::ivec2 first(pixel);
        const glm::ivec2 second = glm::min(first + 1, glm::ivec2(last));
        const glm::vec2 share = pixel - glm::vec2(first);
        const auto readDepth = [this](int x, int y)
        {
            const std::size_t index =
                static_cast<std::size_t>(y) * static_cast<std::size_t>(m_image.width) + static_cast<std::size_t>(x);

            return ReadShare(m_image.pixels[index * BytesPerPixel + Blue]);
        };

        return -Renderer::MaxGroundDepth *
               glm::mix(glm::mix(readDepth(first.x, first.y), readDepth(second.x, first.y), share.x),
                        glm::mix(readDepth(first.x, second.y), readDepth(second.x, second.y), share.x), share.y);
    }

    float GroundMap::ReadDrivingHeight(glm::vec2 place) const
    {
        const auto bridge =
            std::ranges::find_if(m_bridges, [&place](const Bridge& other) { return World::IsOnBridge(other, place); });
        if (bridge == m_bridges.end())
            return ReadHeight(place);

        const float fromMiddle = std::abs(FindPlaceOnBridge(*bridge, place).x);

        return glm::mix(bridge->highHeight, bridge->lowHeight,
                        glm::smoothstep(bridge->flatLength * 0.5f, bridge->length * 0.5f, fromMiddle));
    }

    bool GroundMap::IsOnBridge(glm::vec2 place) const
    {
        return std::ranges::any_of(m_bridges, [&place](const Bridge& bridge) { return World::IsOnBridge(bridge, place); });
    }

    const std::vector<Bridge>& GroundMap::GetBridges() const noexcept
    {
        return m_bridges;
    }

    float GroundMap::ReadWaterDepth(glm::vec2 place) const
    {
        return IsOnBridge(place) ? 0.0f : std::max(Renderer::WaterHeight - ReadHeight(place), 0.0f);
    }

    glm::vec2 GroundMap::ReadCurrent(glm::vec2 place) const
    {
        if (ReadHeight(place) >= Renderer::WaterHeight)
            return glm::vec2(0.0f);

        float shortestWay = std::numeric_limits<float>::max();
        glm::vec2 current(0.0f);
        for (const Renderer::WaterStream& stream : m_streams)
            for (const Renderer::WaterPoint& point : stream.points)
                if (const float way = glm::distance(point.place, place); way < shortestWay)
                {
                    shortestWay = way;
                    current = glm::vec2(point.across.y, -point.across.x) * stream.speed;
                }

        return current;
    }

    const std::vector<Renderer::WaterStream>& GroundMap::GetStreams() const noexcept
    {
        return m_streams;
    }

    bool GroundMap::LooksLike(const GroundMap& other) const
    {
        return m_size == other.m_size && m_image.pixels == other.m_image.pixels && m_streams == other.m_streams;
    }

    std::vector<std::vector<glm::vec2>> GroundMap::CreateDeepWaterOutlines() const
    {
        // From the edge of the water. So the front of a tank reaches over it, but its tracks stay almost dry.
        constexpr float BankWidth = 0.3f;

        std::vector<std::vector<glm::vec2>> outlines;
        for (const std::size_t index : m_deepStreams)
        {
            const Renderer::WaterStream& stream = m_streams[index];
            std::vector<glm::vec2> leftBank;
            std::vector<glm::vec2> rightBank;
            const auto close = [&]
            {
                if (leftBank.size() >= 2)
                {
                    leftBank.insert(leftBank.end(), rightBank.rbegin(), rightBank.rend());
                    outlines.push_back(leftBank);
                }
                leftBank.clear();
                rightBank.clear();
            };

            for (const Renderer::WaterPoint& point : stream.points)
            {
                const glm::vec2 toBank = point.across * (stream.halfWidth - BankWidth);
                if (IsOnBridge(point.place) || IsOnBridge(point.place - toBank) || IsOnBridge(point.place + toBank))
                {
                    close();
                    continue;
                }

                leftBank.push_back(point.place - toBank);
                rightBank.push_back(point.place + toBank);
            }
            close();
        }

        return outlines;
    }

    void GroundMap::VisitPixels(glm::vec2 lowest, glm::vec2 highest, const Unevenness& unevenness,
                                const std::function<void(std::size_t pixel, glm::vec2 place)>& visit) const
    {
        constexpr int MinPixelsForThreads = 16'384; // Starting them takes some time, too

        const glm::vec2 pixelsPerMeter = glm::vec2(m_wholeSize) / m_size;
        const glm::vec2 firstInImage(m_firstPixel);
        const glm::vec2 lastInImage = firstInImage + glm::vec2(m_image.width, m_image.height);
        const glm::ivec2 first(glm::clamp(glm::floor((lowest + m_size * 0.5f) * pixelsPerMeter), firstInImage, lastInImage));
        const glm::ivec2 last(glm::clamp(glm::ceil((highest + m_size * 0.5f) * pixelsPerMeter), firstInImage, lastInImage));
        const auto visitRow = [&](int y)
        {
            for (int x = first.x; x < last.x; ++x)
            {
                const glm::vec2 place = (glm::vec2(x, y) + 0.5f) / pixelsPerMeter - m_size * 0.5f;
                visit(static_cast<std::size_t>(y - m_firstPixel.y) * static_cast<std::size_t>(m_image.width) +
                          static_cast<std::size_t>(x - m_firstPixel.x),
                      place + CalculateUnevenness(place, unevenness.hillsPerMeter) * unevenness.distance);
            }
        };

        std::vector<int> rows(static_cast<std::size_t>(last.y - first.y));
        std::iota(rows.begin(), rows.end(), first.y);
        if ((last.x - first.x) * (last.y - first.y) < MinPixelsForThreads)
            std::for_each(rows.begin(), rows.end(), visitRow);
        else
            std::for_each(std::execution::par, rows.begin(), rows.end(), visitRow);
    }
}
