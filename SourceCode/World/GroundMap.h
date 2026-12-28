#pragma once

#include "Renderer/ImageData.h"
#include "Renderer/WaterData.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <functional>
#include <span>
#include <vector>

namespace SmallCaliber::World
{
    // Many short lines that together look like a smooth curve through the points, at least two.
    [[nodiscard]] std::vector<glm::vec2> CreateCurve(std::span<const glm::vec2> points);

    // What the ground at one place consists of, from 0 to 1. The rest is meadow.
    struct GroundShares
    {
        float dirt = 0.0f;
        float sand = 0.0f;
    };

    // Says what covers the ground at every place of a level: at first a meadow everywhere, then roads and sand are painted on
    // it and brooks are dug into it. The map is a rectangle around the origin; what lies at its edge goes on behind it. All
    // lengths are in meters.
    class GroundMap
    {
    public:
        explicit GroundMap(glm::vec2 size);

        // A road of earth along a smooth curve through all the points, at least two. Between the wheel tracks of a wide road
        // grass is left.
        void PaintRoad(std::span<const glm::vec2> points, float width, bool hasGrassStrip);

        // Sand in the shape of an ellipse. The heading is in radians.
        void PaintSand(glm::vec2 center, glm::vec2 radii, float heading);

        // A brook along a smooth curve through all the points, at least two; the water flows from the first to the last one.
        // It is so shallow that a tank can cross it everywhere. Both banks are bare earth. At a ford it is a little wider, and
        // one sees the bed. Has to come after the roads and the sand, because it washes them away.
        void DigBrook(std::span<const glm::vec2> points, float width, std::span<const glm::vec2> fords);

        // Lets the water flow around a round thing. Nothing happens if there is no water at the place.
        void AddWaterStone(glm::vec2 place, float radius);

        // Red is the amount of earth, green the amount of sand, blue the depth, see Renderer::MaxGroundDepth. The first row
        // lies at the smallest Z.
        [[nodiscard]] const Renderer::ImageData& GetImage() const noexcept;

        [[nodiscard]] glm::vec2 GetSize() const noexcept;

        // Sand lies on top of the earth.
        [[nodiscard]] GroundShares Read(glm::vec2 place) const;

        // How high the ground is: 0 on the meadow, less in the bed of a brook.
        [[nodiscard]] float ReadHeight(glm::vec2 place) const;

        // How deep the water is, 0 on dry ground.
        [[nodiscard]] float ReadWaterDepth(glm::vec2 place) const;

        // Where the water flows and how fast, along X and Z in meters per second. 0 on dry ground.
        [[nodiscard]] glm::vec2 ReadCurrent(glm::vec2 place) const;

        [[nodiscard]] const std::vector<Renderer::WaterStream>& GetStreams() const noexcept;

    private:
        // How far edges are moved at most, and how often they go back and forth.
        struct Unevenness
        {
            float distance = 0.0f;
            float hillsPerMeter = 0.0f;
        };

        static constexpr Unevenness RoughEdge{.distance = 0.34f, .hillsPerMeter = 2.3f};
        static constexpr Unevenness WashedEdge{.distance = 0.24f, .hillsPerMeter = 0.8f}; // Water makes it round

        // Calls the function for every pixel of a rectangle with its place on the ground. The place is moved a little, back
        // and forth, so that no edge is perfectly smooth.
        void VisitPixels(glm::vec2 lowest, glm::vec2 highest, const Unevenness& unevenness,
                         const std::function<void(std::size_t pixel, glm::vec2 place)>& visit) const;

        glm::vec2 m_size;
        Renderer::ImageData m_image;
        std::vector<Renderer::WaterStream> m_streams;
    };
}
