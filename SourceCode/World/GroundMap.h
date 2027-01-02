#pragma once

#include "Renderer/ImageData.h"
#include "Renderer/WaterData.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::World
{
    // Many short lines that together look like a smooth curve through the points, at least two.
    [[nodiscard]] std::vector<glm::vec2> CreateCurve(std::span<const glm::vec2> points);

    // Soft random hills that are always the same at the same place, from -1 to 1 along X and along Z. An edge that is moved by
    // them looks natural.
    [[nodiscard]] glm::vec2 CalculateUnevenness(glm::vec2 place, float hillsPerMeter);

    // What the ground at one place consists of, from 0 to 1. The rest is meadow.
    struct GroundShares
    {
        float dirt = 0.0f;
        float sand = 0.0f;
        float stubble = 0.0f; // What is left on a field after the harvest. Only painted by hand
    };

    // A bridge that is a little higher in its middle. Lengths are in meters.
    struct Bridge
    {
        glm::vec2 place{0.0f}; // Of its middle, X and Z
        float heading = 0.0f;  // In radians. At 0 it leads to the right, counter-clockwise from there
        float length = 12.0f;
        float width = 4.8f;
        float flatLength = 3.0f; // In the middle. Both ramps take the rest
        float lowHeight = 0.04f; // Of the planks at both ends
        float highHeight = 0.54f;
    };

    // From the middle of the bridge: X along it, Y across.
    [[nodiscard]] glm::vec2 FindPlaceOnBridge(const Bridge& bridge, glm::vec2 place);

    // Says what covers the ground at every place of a level: at first a meadow everywhere, then roads and sand are painted on
    // it and brooks are dug into it. The map is a rectangle around the origin; what lies at its edge goes on behind it. All
    // lengths are in meters.
    class GroundMap
    {
    public:
        explicit GroundMap(glm::vec2 size);

        // A road of earth along a smooth curve through all the points, at least two. Between the wheel tracks of a wide road
        // grass is left. Sand that is there already goes away.
        void PaintRoad(std::span<const glm::vec2> points, float width, bool hasGrassStrip);

        // Bare earth and sand in the shape of an ellipse. The heading is in radians, clockwise from above.
        void PaintDirt(glm::vec2 center, glm::vec2 radii, float heading);
        void PaintSand(glm::vec2 center, glm::vec2 radii, float heading);

        // What was painted by hand, see PaintedGround.h. It covers everything that is there already. Its edges stay as they
        // were painted.
        void Paint(const Renderer::ImageData& paint);

        // A brook along a smooth curve through all the points, at least two; the water flows from the first to the last one.
        // It is so shallow that a tank can cross it everywhere. Both banks are bare earth. At a ford it is a little wider, and
        // one sees the bed. Has to come after the roads and the sand, because it washes them away.
        void DigBrook(std::span<const glm::vec2> points, float width, std::span<const glm::vec2> fords);

        // The same, but so deep that no tank can cross it, see CreateDeepWaterOutlines(). It has no fords.
        void DigRiver(std::span<const glm::vec2> points, float width);

        // Leads over the water. Has to come after it. No grass is left under it, or its tips would come through the planks.
        void AddBridge(const Bridge& bridge);

        // An empty map of the same ground that has only the pixels around a rectangle. After the same has been painted on it
        // as on the whole map, it takes a fraction of the time to bring a change there. It cannot be read. Nothing if the
        // rectangle lies outside of the map.
        [[nodiscard]] std::optional<GroundMap> CreatePart(glm::vec2 lowest, glm::vec2 highest) const;

        // Takes the earth and the sand of the part. The water has to be the same.
        void Replace(const GroundMap& part);

        // Where the image of a part begins in the one of the whole map. It is a multiple of PartStep.
        [[nodiscard]] glm::ivec2 GetFirstPixel() const noexcept;

        static constexpr int PartStep = 64;

        // Lets the water flow around a round thing. Nothing happens if there is no water at the place, or on a part.
        void AddWaterStone(glm::vec2 place, float radius);

        // Red is the amount of earth, green the amount of sand, blue the depth, see Renderer::MaxGroundDepth, and alpha
        // says how much of the rest is stubble. The first row
        // lies at the smallest Z.
        [[nodiscard]] const Renderer::ImageData& GetImage() const noexcept;

        [[nodiscard]] glm::vec2 GetSize() const noexcept;

        // Sand lies on top of the earth.
        [[nodiscard]] GroundShares Read(glm::vec2 place) const;

        // How high the ground is: 0 on the meadow, less in the bed of a brook, also under a bridge.
        [[nodiscard]] float ReadHeight(glm::vec2 place) const;

        // The same, but on a bridge it is the height of its planks: where a tank stands.
        [[nodiscard]] float ReadDrivingHeight(glm::vec2 place) const;

        [[nodiscard]] bool IsOnBridge(glm::vec2 place) const;
        [[nodiscard]] const std::vector<Bridge>& GetBridges() const noexcept;

        // How deep the water is, 0 on dry ground and on a bridge.
        [[nodiscard]] float ReadWaterDepth(glm::vec2 place) const;

        // Where the water flows and how fast, along X and Z in meters per second. 0 on dry ground.
        [[nodiscard]] glm::vec2 ReadCurrent(glm::vec2 place) const;

        [[nodiscard]] const std::vector<Renderer::WaterStream>& GetStreams() const noexcept;

        // True if the renderer would show both in the same way.
        [[nodiscard]] bool LooksLike(const GroundMap& other) const;

        // Closed lines around all water that stops a tank. They run a little inside of the banks and leave out the bridges,
        // so a river with a bridge has two of them.
        [[nodiscard]] std::vector<std::vector<glm::vec2>> CreateDeepWaterOutlines() const;

    private:
        // The cross section of a brook or a river, in meters.
        struct Bed
        {
            float depth = 0.0f;
            float bankInside = 0.0f; // How far the bank reaches into the water
            float speed = 0.0f;      // Of the water, per second
        };

        // How far edges are moved at most, and how often they go back and forth.
        struct Unevenness
        {
            float distance = 0.0f;
            float hillsPerMeter = 0.0f;
        };

        // The whole size is in pixels.
        GroundMap(glm::vec2 size, glm::ivec2 wholeSize, glm::ivec2 firstPixel, glm::ivec2 pixelCount);

        [[nodiscard]] bool IsPart() const noexcept;

        static constexpr Unevenness RoughEdge{.distance = 0.34f, .hillsPerMeter = 2.3f};
        static constexpr Unevenness SmoothEdge{};
        static constexpr Unevenness WashedEdge{.distance = 0.24f, .hillsPerMeter = 0.8f}; // Water makes it round

        // Calls the function for every pixel of a rectangle with its place on the ground. The place is moved a little, back
        // and forth, so that no edge is perfectly smooth. Several threads do it at once, so the function may write only what
        // belongs to its pixel.
        void VisitPixels(glm::vec2 lowest, glm::vec2 highest, const Unevenness& unevenness,
                         const std::function<void(std::size_t pixel, glm::vec2 place)>& visit) const;

        // The channel is the one of the map image.
        void PaintEllipse(std::size_t channel, glm::vec2 center, glm::vec2 radii, float heading);

        void Dig(std::span<const glm::vec2> points, float width, std::span<const glm::vec2> fords, const Bed& bed);

        glm::vec2 m_size;
        glm::ivec2 m_wholeSize;     // In pixels. Of a part it is the size of the map that it belongs to
        glm::ivec2 m_firstPixel{0}; // Of the image
        Renderer::ImageData m_image;
        std::vector<Renderer::WaterStream> m_streams;
        std::vector<std::size_t> m_deepStreams; // Their places in the other list
        std::vector<Bridge> m_bridges;
    };
}
