#include "Gameplay/BorderTape.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // 100 x 60 m.
        const std::vector<BorderCorner> Rectangle{BorderCorner{{-50.0f, -30.0f}}, BorderCorner{{50.0f, -30.0f}},
                                                  BorderCorner{{50.0f, 30.0f}}, BorderCorner{{-50.0f, 30.0f}}};

        // With a corner that points into the level, a slanted side and one without the tape.
        const std::vector<BorderCorner> Zigzag{BorderCorner{{-50.0f, -30.0f}}, BorderCorner{{0.0f, -30.0f}},
                                               BorderCorner{{0.0f, 0.0f}},     BorderCorner{{40.0f, 0.0f}, false},
                                               BorderCorner{{50.0f, 10.0f}},   BorderCorner{{50.0f, 30.0f}},
                                               BorderCorner{{-50.0f, 30.0f}}};

        std::vector<Renderer::TapePiece> CreateTape(const std::vector<glm::vec3>& players,
                                                    TapeVisibility visibility = TapeVisibility::NearPlayers, double time = 0.0)
        {
            std::vector<Renderer::TapePiece> tape;
            AddBorderTape(Rectangle, players, visibility, time, tape);

            return tape;
        }

        std::vector<Renderer::TapePiece> CreateWholeTape(const std::vector<BorderCorner>& border)
        {
            std::vector<Renderer::TapePiece> tape;
            AddBorderTape(border, {}, TapeVisibility::Always, 0.0, tape);

            return tape;
        }
    }

    TEST(BorderTapeTests, IsNotSeenFarFromTheEdge)
    {
        EXPECT_TRUE(CreateTape({glm::vec3(0.0f)}).empty());
        EXPECT_TRUE(CreateTape({}).empty());
    }

    TEST(BorderTapeTests, IsClearNextToThePlayerAndFadesOut)
    {
        const std::vector<Renderer::TapePiece> tape = CreateTape({glm::vec3(48.0f, 0.0f, 5.0f)});
        ASSERT_FALSE(tape.empty());

        float greatestOpacity = 0.0f;
        for (const Renderer::TapePiece& piece : tape)
        {
            EXPECT_GE(piece.start.x, 50.0f); // Only the right side
            EXPECT_LT(std::abs(piece.start.z - 5.0f), 11.0f);
            greatestOpacity = std::max(greatestOpacity, piece.startOpacity);
        }
        EXPECT_FLOAT_EQ(greatestOpacity, 1.0f);
        EXPECT_FLOAT_EQ(tape.front().startOpacity, 0.0f);
        EXPECT_FLOAT_EQ(tape.back().endOpacity, 0.0f);
    }

    TEST(BorderTapeTests, IsSeenNearEveryPlayer)
    {
        const glm::vec3 first(48.0f, 0.0f, 0.0f);
        const glm::vec3 second(-48.0f, 0.0f, 0.0f);

        EXPECT_EQ(CreateTape({first, second}).size(), CreateTape({first}).size() + CreateTape({second}).size());
    }

    TEST(BorderTapeTests, CanAlwaysBeSeenAroundTheWholeLevel)
    {
        float length = 0.0f;
        for (const Renderer::TapePiece& piece : CreateTape({}, TapeVisibility::Always))
        {
            EXPECT_EQ(piece.startOpacity, 1.0f);
            EXPECT_EQ(piece.endOpacity, 1.0f);
            length += glm::distance(piece.start, piece.end);

            // Never inside of the level, where tanks drive.
            const bool isOutside = std::abs(piece.start.x) >= 50.0f || std::abs(piece.start.z) >= 30.0f;
            EXPECT_TRUE(isOutside);

            // Otherwise the renderer would take it for the rear side and not draw it.
            EXPECT_GT(glm::cross(piece.end - piece.start, piece.up).y, 0.0f);
        }

        EXPECT_NEAR(length, 2.0f * (100.0f + 60.0f), 5.0f); // The corners add a little
    }

    TEST(BorderTapeTests, IsAClosedRingWithoutASeam)
    {
        const std::vector<Renderer::TapePiece> tape = CreateTape({}, TapeVisibility::Always, 3.0);
        int cornerCount = 0;
        for (std::size_t index = 0; index < tape.size(); ++index)
        {
            const Renderer::TapePiece& piece = tape[index];
            const Renderer::TapePiece& next = tape[(index + 1) % tape.size()];
            EXPECT_EQ(piece.end, next.start);

            // The pattern goes on, at the end of the ring after a whole number of repetitions.
            const float jump = (piece.endPlace - next.startPlace) / Renderer::TapePiece::PatternLength;
            EXPECT_NEAR(jump, std::round(jump), 1e-3f);

            if (piece.up == next.up)
                EXPECT_EQ(piece.endSkew, next.startSkew);
            else
            {
                // Both sides are cut along the same line at 45 degrees.
                EXPECT_EQ(piece.endSkew, 1.0f);
                EXPECT_EQ(next.startSkew, -1.0f);
                ++cornerCount;
            }
        }

        EXPECT_EQ(cornerCount, 4);
    }

    TEST(BorderTapeTests, FollowsCornersThatPointIntoTheLevel)
    {
        std::vector<BorderCorner> border = Zigzag;
        for (BorderCorner& corner : border)
            corner.hasTape = true;

        const std::vector<Renderer::TapePiece> tape = CreateWholeTape(border);
        float mostNegativeSkew = 0.0f;
        for (std::size_t index = 0; index < tape.size(); ++index)
        {
            const Renderer::TapePiece& piece = tape[index];
            const Renderer::TapePiece& next = tape[(index + 1) % tape.size()];
            EXPECT_EQ(piece.end, next.start);
            EXPECT_GT(glm::cross(piece.end - piece.start, piece.up).y, 0.0f);

            if (piece.up != next.up)
            {
                // Both sides are cut along the same line.
                EXPECT_FLOAT_EQ(piece.endSkew, -next.startSkew);
                const glm::vec3 cut = piece.up + glm::normalize(piece.end - piece.start) * piece.endSkew;
                const glm::vec3 nextCut = next.up + glm::normalize(next.end - next.start) * next.startSkew;
                EXPECT_NEAR(glm::distance(cut, nextCut), 0.0f, 0.001f);
                mostNegativeSkew = std::min(mostNegativeSkew, piece.endSkew);
            }
        }
        EXPECT_FLOAT_EQ(mostNegativeSkew, -1.0f);
    }

    TEST(BorderTapeTests, SideWithoutTapeStaysFreeAndItsNeighborsFadeOut)
    {
        const std::vector<Renderer::TapePiece> tape = CreateWholeTape(Zigzag);

        int endCount = 0;
        for (std::size_t index = 0; index < tape.size(); ++index)
        {
            const Renderer::TapePiece& piece = tape[index];
            const bool isSlanted = std::abs(piece.up.x) > 0.1f && std::abs(piece.up.z) > 0.1f;
            EXPECT_FALSE(isSlanted);

            if (piece.end != tape[(index + 1) % tape.size()].start)
            {
                EXPECT_EQ(piece.endOpacity, 0.0f);
                EXPECT_EQ(tape[(index + 1) % tape.size()].startOpacity, 0.0f);
                ++endCount;
            }
        }
        EXPECT_EQ(endCount, 1);
    }

    TEST(BorderTapeTests, DirectionOfTheCornersDoesNotMatter)
    {
        // The other way round, a corner stands before the side that was behind it.
        std::vector<BorderCorner> reversed;
        for (std::size_t index = Zigzag.size(); index-- > 0;)
            reversed.push_back(BorderCorner{Zigzag[(index + 1) % Zigzag.size()].place, Zigzag[index].hasTape});

        const std::vector<Renderer::TapePiece> tape = CreateWholeTape(Zigzag);
        const std::vector<Renderer::TapePiece> other = CreateWholeTape(reversed);

        ASSERT_EQ(tape.size(), other.size());
        for (const Renderer::TapePiece& piece : tape)
            EXPECT_TRUE(std::ranges::any_of(other,
                                            [&piece](const Renderer::TapePiece& candidate)
                                            {
                                                return glm::distance(piece.start, candidate.start) < 0.001f &&
                                                       glm::distance(piece.up, candidate.up) < 0.001f;
                                            }));
    }

    // Two turns may be so near to each other that one word reaches both.
    TEST(BorderTapeTests, AllPiecesUnderAWordKnowTheSameTurn)
    {
        const std::vector<Renderer::TapePiece> tape = CreateWholeTape(Zigzag);
        constexpr float Length = Renderer::TapePiece::PatternLength;
        for (std::size_t index = 1; index < tape.size(); ++index)
        {
            const auto findPattern = [](const Renderer::TapePiece& piece)
            { return std::floor((piece.startPlace + piece.endPlace) * 0.5f / Length); };
            if (findPattern(tape[index]) == findPattern(tape[index - 1]))
                EXPECT_EQ(tape[index].turnPlace, tape[index - 1].turnPlace);
        }
    }

    TEST(BorderTapeTests, WordsAreNeverUpsideDown)
    {
        for (const Renderer::TapePiece& piece : CreateTape({}, TapeVisibility::Always))
        {
            // Up on the screen is -Z.
            const float upOnScreen = piece.areWordsTurned > 0.5f ? piece.up.z : -piece.up.z;
            EXPECT_GE(upOnScreen, 0.0f);
        }
    }

    TEST(BorderTapeTests, PiecesMeetExactly)
    {
        const std::vector<Renderer::TapePiece> tape = CreateTape({glm::vec3(0.0f, 0.0f, -28.0f)});
        ASSERT_GT(tape.size(), 10u);

        for (std::size_t index = 1; index < tape.size(); ++index)
        {
            EXPECT_EQ(tape[index].start, tape[index - 1].end);
            EXPECT_EQ(tape[index].startPlace, tape[index - 1].endPlace);
            EXPECT_EQ(tape[index].startOpacity, tape[index - 1].endOpacity);
        }
    }

    TEST(BorderTapeTests, PatternMovesAndStaysExactInALongGame)
    {
        const auto findPlace = [](double time) { return CreateTape({}, TapeVisibility::Always, time).front().startPlace; };

        EXPECT_LT(findPlace(1.0), findPlace(0.0)); // The words go forwards

        constexpr double Day = 24.0 * 60.0 * 60.0;
        EXPECT_LE(std::abs(findPlace(Day)), Renderer::TapePiece::PatternLength);
    }
}
