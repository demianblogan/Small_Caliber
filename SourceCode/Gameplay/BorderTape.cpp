#include "Gameplay/BorderTape.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // In meters.
        constexpr float Width = 1.05f;
        constexpr float HeightAboveGround = 0.8f; // Over the grass
        constexpr float ClearDistance = 4.5f;     // From the middle of the tank
        constexpr float FadeDistance = 10.0f;

        constexpr double Speed = 0.63; // Meters per second

        // Before a corner the cuts of the tape turn little by little on this length. A long bend would make the straight tape
        // look curved, a short one would press the words together.
        constexpr float BendLength = 1.6f;

        // One side of the level. The ends are in the middle of the tape.
        struct Side
        {
            glm::vec3 start{0.0f};
            glm::vec3 end{0.0f};
            glm::vec3 outwards{0.0f};
            bool areWordsTurned = false;
        };

        // The tape lies flat above the ground, right behind the edge: the camera looks from above, and an upright tape would
        // hardly be seen on the left and on the right. The sides go clockwise from the lower left corner. The words have
        // their upper edge outside, only at the bottom of the screen it is the other way round.
        std::array<Side, 4> CreateSides(const World::LevelSize& levelSize)
        {
            const float right = (levelSize.width + Width) * 0.5f;
            const float bottom = (levelSize.depth + Width) * 0.5f;
            const glm::vec3 lowerLeft(-right, HeightAboveGround, bottom);
            const glm::vec3 upperLeft(-right, HeightAboveGround, -bottom);
            const glm::vec3 upperRight(right, HeightAboveGround, -bottom);
            const glm::vec3 lowerRight(right, HeightAboveGround, bottom);

            return {
                Side{.start = lowerLeft, .end = upperLeft, .outwards = {-1.0f, 0.0f, 0.0f}},
                Side{.start = upperLeft, .end = upperRight, .outwards = {0.0f, 0.0f, -1.0f}},
                Side{.start = upperRight, .end = lowerRight, .outwards = {1.0f, 0.0f, 0.0f}},
                Side{.start = lowerRight, .end = lowerLeft, .outwards = {0.0f, 0.0f, 1.0f}, .areWordsTurned = true},
            };
        }

        // See TapePiece::startSkew. At a corner two sides are cut at 45 degrees.
        float CalculateSkew(float distanceToStart, float distanceToEnd)
        {
            return std::max(1.0f - distanceToEnd / BendLength, 0.0f) - std::max(1.0f - distanceToStart / BendLength, 0.0f);
        }

        float CalculateOpacity(const glm::vec3& point, std::span<const glm::vec3> playerPositions, TapeVisibility visibility)
        {
            if (visibility == TapeVisibility::Always)
                return 1.0f;

            float opacity = 0.0f;
            for (const glm::vec3& position : playerPositions)
            {
                const float distance = glm::distance(glm::vec2(point.x, point.z), glm::vec2(position.x, position.z));
                opacity = std::max(opacity, 1.0f - glm::smoothstep(ClearDistance, FadeDistance, distance));
            }

            return opacity;
        }
    }

    void AddBorderTape(const World::LevelSize& levelSize, std::span<const glm::vec3> playerPositions,
                       TapeVisibility visibility, double time, std::vector<Renderer::TapePiece>& tape)
    {
        // The opacity changes evenly along a piece, so the pieces are short.
        constexpr float MaxPieceLength = 1.0f;

        const std::array<Side, 4> sides = CreateSides(levelSize);
        const float sideLength = glm::distance(sides[0].start, sides[0].end);
        const float topLength = glm::distance(sides[1].start, sides[1].end);
        const float ringLength = 2.0f * (sideLength + topLength);

        // The pattern is stretched a little, so that it fits into the ring a whole number of times and has no seam.
        constexpr float PatternLength = Renderer::TapePiece::PatternLength;
        const float stretch = std::max(std::round(ringLength / PatternLength), 1.0f) * PatternLength / ringLength;

        // The pattern starts anew after its length, so the number stays small and exact in a long game. Going back on the
        // pattern moves the words in the direction in which they are read.
        const auto shift = static_cast<float>(-std::fmod(time * Speed, double{PatternLength}));

        // Both lower corners. The left one is at the start of the ring and at its end.
        const std::array turnPlaces{shift, shift + (ringLength - topLength) * stretch, shift + ringLength * stretch};

        float distanceOfSide = 0.0f; // From the start of the ring
        for (const Side& side : sides)
        {
            const float length = glm::distance(side.start, side.end);
            const int pieceCount = static_cast<int>(std::ceil(length / MaxPieceLength));

            Renderer::TapePiece piece{
                .end = side.start,
                .endPlace = shift + distanceOfSide * stretch,
                .up = side.outwards,
                .halfWidth = Width * 0.5f,
                .endSkew = CalculateSkew(0.0f, length),
                .endOpacity = CalculateOpacity(side.start, playerPositions, visibility),
                .areWordsTurned = side.areWordsTurned ? 1.0f : 0.0f,
            };
            for (int index = 1; index <= pieceCount; ++index)
            {
                // A piece starts where the one before it ends.
                piece.start = piece.end;
                piece.startPlace = piece.endPlace;
                piece.startSkew = piece.endSkew;
                piece.startOpacity = piece.endOpacity;

                const float way = static_cast<float>(index) / static_cast<float>(pieceCount);
                piece.end = glm::mix(side.start, side.end, way);
                piece.endPlace = shift + (distanceOfSide + length * way) * stretch;
                piece.endSkew = CalculateSkew(length * way, length * (1.0f - way));
                piece.endOpacity = CalculateOpacity(piece.end, playerPositions, visibility);

                piece.turnPlace = *std::ranges::min_element(turnPlaces, {}, [&piece](float place)
                                                            { return std::abs(place - piece.startPlace); });

                if (piece.startOpacity > 0.0f || piece.endOpacity > 0.0f)
                    tape.push_back(piece);
            }

            distanceOfSide += length;
        }
    }
}
