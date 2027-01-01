#include "Gameplay/EnemyPost.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    TEST(EnemyPostTests, PostIsThePlaceTheRouteOrTheEndOfTheWay)
    {
        EnemyPlace enemy{.place = {1.0f, 2.0f}};
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{1.0f, 2.0f}}));

        enemy.route = {{5.0f, 2.0f}, {5.0f, 9.0f}};
        enemy.order = EnemyOrder::DriveTo;
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{5.0f, 9.0f}}));

        enemy.order = EnemyOrder::Patrol;
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{1.0f, 2.0f}, {5.0f, 2.0f}, {5.0f, 9.0f}}));

        enemy.isRouteClosed = true;
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{1.0f, 2.0f}, {5.0f, 2.0f}, {5.0f, 9.0f}, {1.0f, 2.0f}}));
    }

    TEST(EnemyPostTests, NearestPointIsOnAPieceOrAtItsEnd)
    {
        const std::vector<glm::vec2> line{{0.0f, 0.0f}, {10.0f, 0.0f}, {10.0f, 10.0f}};

        EXPECT_EQ(FindNearestPoint(line, {4.0f, 3.0f}), glm::vec2(4.0f, 0.0f));
        EXPECT_EQ(FindNearestPoint(line, {-3.0f, -4.0f}), glm::vec2(0.0f, 0.0f));
        EXPECT_EQ(FindNearestPoint(line, {13.0f, 6.0f}), glm::vec2(10.0f, 6.0f));
        EXPECT_EQ(FindNearestPoint(std::vector<glm::vec2>{{2.0f, 2.0f}}, {9.0f, 9.0f}), glm::vec2(2.0f, 2.0f));
    }
}
