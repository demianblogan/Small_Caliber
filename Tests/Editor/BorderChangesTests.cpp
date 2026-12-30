#include "Editor/BorderChanges.h"
#include "Gameplay/LevelBorder.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Editor
{
    using Gameplay::BorderCorner;
    using Gameplay::FindBorderMistake;

    namespace
    {
        // A rectangle; the upper side comes first, and the right one has no tape.
        Border CreateBorder()
        {
            return {BorderCorner{{-30.0f, -20.0f}}, BorderCorner{{30.0f, -20.0f}, false}, BorderCorner{{30.0f, 20.0f}},
                    BorderCorner{{-30.0f, 20.0f}}};
        }
    }

    TEST(BorderChangesTests, CornerIsAlignedWithItsNeighbors)
    {
        const Border border = CreateBorder();

        EXPECT_EQ(AlignCorner(border, 1, {30.6f, -19.5f}, 1.0f), glm::vec2(30.0f, -20.0f));
        EXPECT_EQ(AlignCorner(border, 1, {40.0f, -19.5f}, 1.0f), glm::vec2(40.0f, -20.0f));
        EXPECT_EQ(AlignCorner(border, 1, {40.0f, -25.0f}, 1.0f), glm::vec2(40.0f, -25.0f));
    }

    TEST(BorderChangesTests, SideMovesOnlyAcrossItself)
    {
        const Border border = MoveSide(CreateBorder(), 1, {5.0f, 7.0f}); // The right one

        EXPECT_EQ(border[1].place, glm::vec2(35.0f, -20.0f));
        EXPECT_EQ(border[2].place, glm::vec2(35.0f, 20.0f));
        EXPECT_EQ(border[0].place, glm::vec2(-30.0f, -20.0f));
    }

    TEST(BorderChangesTests, LastSideEndsAtTheFirstCorner)
    {
        const Border border = MoveSide(CreateBorder(), 3, {-4.0f, 0.0f});

        EXPECT_EQ(border[3].place, glm::vec2(-34.0f, 20.0f));
        EXPECT_EQ(border[0].place, glm::vec2(-34.0f, -20.0f));
    }

    TEST(BorderChangesTests, NewCornerLiesOnItsSide)
    {
        const Border border = AddCorner(CreateBorder(), 1, {33.0f, 5.0f});

        ASSERT_EQ(border.size(), 5u);
        EXPECT_EQ(border[2].place, glm::vec2(30.0f, 5.0f));
        EXPECT_FALSE(border[1].hasTape);
        EXPECT_FALSE(border[2].hasTape);
        EXPECT_TRUE(border[3].hasTape);
        EXPECT_FALSE(FindBorderMistake(border).has_value());
    }

    TEST(BorderChangesTests, NewCornerCanBeRemoved)
    {
        const Border border = RemoveCorner(AddCorner(CreateBorder(), 3, {-30.0f, 0.0f}), 4);

        ASSERT_EQ(border.size(), 4u);
        EXPECT_EQ(border[3].place, glm::vec2(-30.0f, 20.0f));
    }

    TEST(BorderChangesTests, BadBordersAreFound)
    {
        const Border border = CreateBorder();

        EXPECT_FALSE(FindBorderMistake(border).has_value());
        EXPECT_TRUE(FindBorderMistake(MoveCorner(border, 0, {40.0f, 0.0f})).has_value());     // Crosses the right side
        EXPECT_TRUE(FindBorderMistake(MoveCorner(border, 0, {29.0f, -20.0f})).has_value());   // Too short
        EXPECT_TRUE(FindBorderMistake(RemoveCorner(RemoveCorner(border, 0), 0)).has_value()); // Only two corners
    }

    TEST(BorderChangesTests, CornerStaysInTheLargestLevel)
    {
        EXPECT_EQ(MoveCorner(CreateBorder(), 0, {-900.0f, -20.123f})[0].place, glm::vec2(-250.0f, -20.12f));
    }
}
