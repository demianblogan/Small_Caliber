#pragma once

#include "Renderer/ImageData.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <functional>
#include <span>

namespace SmallCaliber::World
{
    // What the ground at one place consists of, from 0 to 1. The rest is meadow.
    struct GroundShares
    {
        float dirt = 0.0f;
        float sand = 0.0f;
    };

    // Says what covers the ground at every place of a level: at first a meadow everywhere, then roads and sand are painted on
    // it. The map is a rectangle around the origin; what lies at its edge goes on behind it. All lengths are in meters.
    class GroundMap
    {
    public:
        explicit GroundMap(glm::vec2 size);

        // A road of earth along a smooth curve through all the points, at least two. Between the wheel tracks of a wide road
        // grass is left.
        void PaintRoad(std::span<const glm::vec2> points, float width, bool hasGrassStrip);

        // Sand in the shape of an ellipse. The heading is in radians.
        void PaintSand(glm::vec2 center, glm::vec2 radii, float heading);

        // Red is the amount of earth, green the amount of sand. The first row lies at the smallest Z.
        [[nodiscard]] const Renderer::ImageData& GetImage() const noexcept;

        [[nodiscard]] glm::vec2 GetSize() const noexcept;

        // Sand lies on top of the earth.
        [[nodiscard]] GroundShares Read(glm::vec2 place) const;

    private:
        // Calls the function for every pixel of a rectangle with its place on the ground. The place is moved a little, back
        // and forth, so that no edge is perfectly smooth.
        void VisitPixels(glm::vec2 lowest, glm::vec2 highest,
                         const std::function<void(std::size_t pixel, glm::vec2 place)>& visit) const;

        glm::vec2 m_size;
        Renderer::ImageData m_image;
    };
}
