#pragma once

#include "Renderer/ImageData.h"
#include "World/PaintedGround.h"

#include <glm/vec2.hpp>

#include <vector>

namespace SmallCaliber::Editor
{
    // In the order of the channels in the picture, see World::PaintedGround.
    enum class GroundMaterial
    {
        Dirt,
        Sand,
        Meadow,
        Stubble,
    };

    enum class BrushShape
    {
        Round,
        Square,
    };

    struct GroundBrush
    {
        GroundMaterial material = GroundMaterial::Dirt;
        BrushShape shape = BrushShape::Round;
        float radius = 3.0f;         // In meters. Half of the side of a square
        int softnessInPercent = 50;  // The part of the radius where the paint becomes thinner
        int unevennessInPercent = 0; // How far the edge runs in and out. At 0 it is a clean circle or square
    };

    // A rectangle on the ground.
    struct GroundArea
    {
        glm::vec2 lowest{0.0f}; // X and Z
        glm::vec2 highest{0.0f};
    };

    [[nodiscard]] GroundArea Unite(const GroundArea& first, const GroundArea& second);

    // One way of the brush over the ground, from pressing the button to releasing it. Where the way crosses itself, the paint
    // does not become thicker: otherwise a soft edge would get hard while the hand trembles.
    class GroundStroke
    {
    public:
        // The size is the one of the ground map in meters: nothing behind it can be painted.
        GroundStroke(const World::PaintedGround& before, glm::vec2 mapSize, const GroundBrush& brush);

        // Pulls the brush along a line and returns where the picture may have changed.
        GroundArea Add(glm::vec2 start, glm::vec2 end);

        // What was painted before together with the stroke. Its edges may be black.
        [[nodiscard]] const Renderer::ImageData& GetImage() const noexcept;

    private:
        Renderer::ImageData m_before;
        Renderer::ImageData m_image;
        std::vector<float> m_shares; // Of the new paint, for every pixel
        GroundBrush m_brush;
    };
}
