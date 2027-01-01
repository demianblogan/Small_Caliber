#include "Gameplay/TumblingPiece.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    constexpr float TickTime = 1.0f / 60.0f;

    // An upright board of a fence that has been hit.
    TumblingPiece CreateBoard()
    {
        return TumblingPiece{.halfSize = glm::vec3(0.08f, 0.60f, 0.025f),
                             .position = glm::vec3(0.0f, 0.66f, 0.0f),
                             .velocity = glm::vec3(0.7f, 2.0f, -5.0f),
                             .spin = glm::vec3(-3.0f, 1.0f, 0.5f)};
    }

    TEST(TumblingPieceTests, BoardComesToRestFlatOnTheFloor)
    {
        TumblingPiece board = CreateBoard();
        for (int tick = 0; tick < 360 && !board.isResting; ++tick)
            Tumble(board, 0.0f, TickTime);

        EXPECT_TRUE(board.isResting);
        EXPECT_NEAR(board.position.y, board.halfSize.z, 0.03f);

        // Its thin side looks up or down.
        const glm::vec3 front = board.rotation * glm::vec3(0.0f, 0.0f, 1.0f);
        EXPECT_GT(std::abs(front.y), 0.97f);

        // It has flown ahead, but not out of sight.
        EXPECT_LT(board.position.z, -1.0f);
        EXPECT_GT(board.position.z, -9.0f);
    }

    TEST(TumblingPieceTests, NeverGetsFasterOnTheFloor)
    {
        TumblingPiece board = CreateBoard();
        float highest = 0.0f;
        for (int tick = 0; tick < 360; ++tick)
        {
            Tumble(board, 0.0f, TickTime);
            highest = std::max(highest, board.position.y);
            ASSERT_LT(glm::length(board.velocity), 9.0f) << tick;
        }

        EXPECT_LT(highest, 1.5f);
    }

    TEST(TumblingPieceTests, PieceBelowTheFloorComesUpSoftly)
    {
        TumblingPiece post{.halfSize = glm::vec3(0.09f, 0.72f, 0.09f), .position = glm::vec3(0.0f, 0.62f, 0.0f)};
        constexpr float Floor = 0.38f;
        for (int tick = 0; tick < 240; ++tick)
        {
            const float height = post.position.y;
            Tumble(post, Floor, TickTime);
            ASSERT_LT(post.position.y - height, 0.05f) << tick;
        }

        EXPECT_GT(post.position.y, Floor);
    }

    TEST(TumblingPieceTests, LongPieceDoesNotStayOnItsEnd)
    {
        // A post of a shed, which stands firmly, and a long board from its roof.
        for (const glm::vec3 halfSize : {glm::vec3(0.11f, 1.5f, 0.11f), glm::vec3(0.22f, 2.8f, 0.03f)})
        {
            TumblingPiece piece{.halfSize = halfSize, .position = glm::vec3(0.0f, halfSize.y, 0.0f)};
            for (int tick = 0; tick < 300 && !piece.isResting; ++tick)
                Tumble(piece, 0.0f, TickTime);

            EXPECT_TRUE(piece.isResting);
            EXPECT_LT(piece.position.y, 0.3f);
        }
    }
}
