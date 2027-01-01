#include "Editor/RangeView.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyOrder;
    using Gameplay::EnemyPlace;

    TEST(RangeViewTests, PostIsThePlaceTheRouteOrTheEndOfTheWay)
    {
        EnemyPlace enemy{.place = {1.0f, 2.0f}};
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{1.0f, 2.0f}}));

        enemy.route = {{5.0f, 2.0f}, {5.0f, 9.0f}};
        enemy.order = EnemyOrder::DriveTo;
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{5.0f, 9.0f}}));

        enemy.order = EnemyOrder::Patrol;
        EXPECT_EQ(CollectPost(enemy), (std::vector<glm::vec2>{{1.0f, 2.0f}, {5.0f, 2.0f}, {5.0f, 9.0f}}));
    }
}
