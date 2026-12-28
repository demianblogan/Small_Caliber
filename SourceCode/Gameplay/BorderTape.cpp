#include "Gameplay/BorderTape.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>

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

        // Before a corner of 90 degrees the cuts of the tape turn little by little on this length, before a flatter one on a
        // shorter length. A long bend would make the straight tape look curved, a short one would press the words together.
        constexpr float BendLength = 1.6f;

        // Where the next side has no tape, this one fades out on this length.
        constexpr float EndLength = 1.5f;

        // One side of the level. The ends are in the middle of the tape.
        struct Side
        {
            glm::vec2 start{0.0f};
            glm::vec2 end{0.0f};
            glm::vec2 direction{0.0f}; // From the start to the end
            glm::vec2 outwards{0.0f};

            // How far the cut at a corner goes forwards on a meter outwards: the tangent of half the angle between both
            // sides. Below 0 at a corner that points into the level.
            float startTurn = 0.0f;
            float endTurn = 0.0f;

            bool hasTape = true;
            bool isStartOpen = false; // There the side next to it has no tape
            bool isEndOpen = false;
            bool areWordsTurned = false;
        };

        // The corners clockwise as they are seen from above, beginning with the first one.
        std::vector<BorderCorner> SortClockwise(std::span<const BorderCorner> border)
        {
            float doubledArea = 0.0f;
            for (std::size_t index = 0; index < border.size(); ++index)
            {
                const glm::vec2 place = border[index].place;
                const glm::vec2 next = border[(index + 1) % border.size()].place;
                doubledArea += place.x * next.y - place.y * next.x;
            }

            std::vector<BorderCorner> corners(border.begin(), border.end());
            if (doubledArea < 0.0f)
                // The tape belongs to the side behind a corner, and that is now the one before it.
                for (std::size_t index = 0; index < border.size(); ++index)
                {
                    corners[index].place = border[(border.size() - index) % border.size()].place;
                    corners[index].hasTape = border[border.size() - 1 - index].hasTape;
                }

            return corners;
        }

        // The words have their upper edge outside, only at the bottom of the screen it is the other way round. On upright
        // sides both are good, so there they only follow the sides around them: they have to fade out where they turn.
        void TurnWords(std::vector<Side>& sides)
        {
            constexpr float Upright = 0.01f;

            for (Side& side : sides)
                side.areWordsTurned = side.outwards.y > Upright;

            for (std::size_t index = 0; index < sides.size(); ++index)
                if (std::abs(sides[index].outwards.y) <= Upright)
                    sides[index].areWordsTurned = sides[(index + sides.size() - 1) % sides.size()].areWordsTurned &&
                                                  sides[(index + 1) % sides.size()].areWordsTurned;
        }

        // The tape lies flat above the ground, right behind the edge: the camera looks from above, and an upright tape would
        // hardly be seen on the left and on the right.
        std::vector<Side> CreateSides(std::span<const BorderCorner> border)
        {
            const std::vector<BorderCorner> corners = SortClockwise(border);
            std::vector<Side> sides(corners.size());
            for (std::size_t index = 0; index < sides.size(); ++index)
            {
                Side& side = sides[index];
                side.start = corners[index].place;
                side.end = corners[(index + 1) % corners.size()].place;
                side.direction = glm::normalize(side.end - side.start);
                side.outwards = glm::vec2(side.direction.y, -side.direction.x);
                side.hasTape = corners[index].hasTape;
            }

            for (std::size_t index = 0; index < sides.size(); ++index)
            {
                Side& side = sides[index];
                Side& next = sides[(index + 1) % sides.size()];
                const glm::vec2 corner = side.end;
                if (side.hasTape && next.hasTape)
                {
                    const float turn = (side.direction.x * next.direction.y - side.direction.y * next.direction.x) /
                                       (1.0f + glm::dot(side.direction, next.direction));
                    side.endTurn = next.startTurn = turn;
                    side.end = next.start = corner + (side.outwards + side.direction * turn) * (Width * 0.5f);
                }
                else
                {
                    side.isEndOpen = next.isStartOpen = true;
                    side.end = corner + side.outwards * (Width * 0.5f);
                    next.start = corner + next.outwards * (Width * 0.5f);
                }
            }
            TurnWords(sides);

            return sides;
        }

        // How much of a turn is reached at this distance from the corner. On a short side both bends share the length.
        float CalculateBend(float turn, float distance, float sideLength)
        {
            const float length = std::min(BendLength * std::abs(turn), sideLength * 0.5f);

            return length > 0.0f ? turn * std::max(1.0f - distance / length, 0.0f) : 0.0f;
        }

        // See TapePiece::startSkew.
        float CalculateSkew(const Side& side, float distance, float length)
        {
            return CalculateBend(side.endTurn, length - distance, length) - CalculateBend(side.startTurn, distance, length);
        }

        float CalculateOpacityOfSide(const Side& side, float distance, float length)
        {
            const float start = side.isStartOpen ? glm::smoothstep(0.0f, EndLength, distance) : 1.0f;
            const float end = side.isEndOpen ? glm::smoothstep(0.0f, EndLength, length - distance) : 1.0f;

            return start * end;
        }

        float CalculateOpacity(const glm::vec2& point, std::span<const glm::vec3> playerPositions, TapeVisibility visibility)
        {
            if (visibility == TapeVisibility::Always)
                return 1.0f;

            float opacity = 0.0f;
            for (const glm::vec3& position : playerPositions)
            {
                const float distance = glm::distance(point, glm::vec2(position.x, position.z));
                opacity = std::max(opacity, 1.0f - glm::smoothstep(ClearDistance, FadeDistance, distance));
            }

            return opacity;
        }
    }

    void AddBorderTape(std::span<const BorderCorner> border, std::span<const glm::vec3> playerPositions,
                       TapeVisibility visibility, double time, std::vector<Renderer::TapePiece>& tape)
    {
        // The opacity changes evenly along a piece, so the pieces are short.
        constexpr float MaxPieceLength = 1.0f;

        const std::vector<Side> sides = CreateSides(border);
        float ringLength = 0.0f;
        for (const Side& side : sides)
            ringLength += glm::distance(side.start, side.end);

        // The pattern is stretched a little, so that it fits into the ring a whole number of times and has no seam.
        constexpr float PatternLength = Renderer::TapePiece::PatternLength;
        const float stretch = std::max(std::round(ringLength / PatternLength), 1.0f) * PatternLength / ringLength;

        // The pattern starts anew after its length, so the number stays small and exact in a long game. Going back on the
        // pattern moves the words in the direction in which they are read.
        const auto shift = static_cast<float>(-std::fmod(time * Speed, double{PatternLength}));

        // Where the words turn, and the same one ring before and behind: the ring has no end.
        std::vector<float> turnPlaces;
        float distanceOfSide = 0.0f; // From the start of the ring
        for (std::size_t index = 0; index < sides.size(); ++index)
        {
            const Side& previous = sides[(index + sides.size() - 1) % sides.size()];
            if (previous.areWordsTurned != sides[index].areWordsTurned)
                for (const float ring : {-1.0f, 0.0f, 1.0f})
                    turnPlaces.push_back(shift + (distanceOfSide + ringLength * ring) * stretch);
            distanceOfSide += glm::distance(sides[index].start, sides[index].end);
        }

        distanceOfSide = 0.0f;
        for (const Side& side : sides)
        {
            const float length = glm::distance(side.start, side.end);
            const int pieceCount = side.hasTape ? static_cast<int>(std::ceil(length / MaxPieceLength)) : 0;

            const auto calculateOpacity = [&](const glm::vec2& point, float distance)
            { return CalculateOpacity(point, playerPositions, visibility) * CalculateOpacityOfSide(side, distance, length); };

            Renderer::TapePiece piece{
                .end = glm::vec3(side.start.x, HeightAboveGround, side.start.y),
                .endPlace = shift + distanceOfSide * stretch,
                .up = glm::vec3(side.outwards.x, 0.0f, side.outwards.y),
                .halfWidth = Width * 0.5f,
                .endSkew = CalculateSkew(side, 0.0f, length),
                .endOpacity = calculateOpacity(side.start, 0.0f),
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
                const glm::vec2 end = glm::mix(side.start, side.end, way);
                piece.end = glm::vec3(end.x, HeightAboveGround, end.y);
                piece.endPlace = shift + (distanceOfSide + length * way) * stretch;
                piece.endSkew = CalculateSkew(side, length * way, length);
                piece.endOpacity = calculateOpacity(end, length * way);

                // The turn that is nearest to the words on this piece, so that all pieces under them agree. The words stand in
                // the middle of the pattern.
                const float middle = (piece.startPlace + piece.endPlace) * 0.5f;
                const float wordsPlace = (std::floor(middle / PatternLength) + 0.5f) * PatternLength;
                if (!turnPlaces.empty())
                    piece.turnPlace = *std::ranges::min_element(turnPlaces, {}, [wordsPlace](float place)
                                                                { return std::abs(place - wordsPlace); });

                if (piece.startOpacity > 0.0f || piece.endOpacity > 0.0f)
                    tape.push_back(piece);
            }

            distanceOfSide += length;
        }
    }
}
