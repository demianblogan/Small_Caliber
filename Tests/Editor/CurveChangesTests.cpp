#include "Editor/CurveChanges.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/LevelFile.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;

    namespace
    {
        constexpr float Tolerance = 0.011f; // Places are rounded to a centimeter

        // Straight from the left to the right, with a ford in the middle.
        Curve CreateBrook()
        {
            return Curve{.kind = CurveKind::Brook,
                         .points = {{-20.0f, 0.0f}, {0.0f, 0.0f}, {20.0f, 0.0f}},
                         .width = 3.0f,
                         .hasEdgeStones = false,
                         .fords = {{5.0f, 0.0f}}};
        }

        Curve CreateRoad()
        {
            return Curve{.kind = CurveKind::Road, .points = {{0.0f, 15.0f}, {0.0f, -15.0f}}, .width = 5.0f};
        }
    }

    TEST(CurveChangesTests, CurveComesBackAsItWasAdded)
    {
        const ChangedCurve withRoad = AddCurve(CreateNewLevel("Meadow"), CreateRoad());
        const ChangedCurve withBoth = AddCurve(withRoad.level, CreateBrook());

        EXPECT_EQ(CollectCurves(withBoth.level).size(), 2u);
        EXPECT_EQ(GetCurve(withBoth.level, withRoad.id), CreateRoad());
        EXPECT_EQ(GetCurve(withBoth.level, withBoth.id), CreateBrook());
        EXPECT_TRUE(Gameplay::ParseLevel(Gameplay::ConvertToJSON(withBoth.level)).has_value());
    }

    TEST(CurveChangesTests, RoadBecomesARiver)
    {
        const ChangedCurve added = AddCurve(CreateNewLevel("Meadow"), CreateRoad());

        const ChangedCurve changed = ReplaceCurve(added.level, added.id, ChangeKind(CreateRoad(), CurveKind::River));

        EXPECT_TRUE(changed.level.roads.empty());
        ASSERT_EQ(changed.level.streams.size(), 1u);
        EXPECT_EQ(changed.level.streams.front().kind, Gameplay::StreamKind::River);
        EXPECT_FALSE(changed.id.isRoad);
        EXPECT_FLOAT_EQ(changed.level.streams.front().width, GetWidthLimits(CurveKind::River).usual);
    }

    TEST(CurveChangesTests, RiverHasNoFords)
    {
        const Curve river = ChangeKind(CreateBrook(), CurveKind::River);

        EXPECT_TRUE(river.fords.empty());
        const ChangedCurve added = AddCurve(CreateNewLevel("Meadow"), river);
        EXPECT_TRUE(Gameplay::ParseLevel(Gameplay::ConvertToJSON(added.level)).has_value());
    }

    TEST(CurveChangesTests, RemovedCurveIsGone)
    {
        const ChangedCurve added = AddCurve(CreateNewLevel("Meadow"), CreateBrook());

        EXPECT_TRUE(CollectCurves(RemoveCurve(added.level, added.id)).empty());
    }

    TEST(CurveChangesTests, FordStaysOnTheCurve)
    {
        const Curve bent = MovePoint(CreateBrook(), 1, {0.0f, 10.0f});

        const glm::vec2 ford = bent.fords.front();
        EXPECT_GT(ford.y, 5.0f);
        EXPECT_LT(glm::distance(FindNearestPlace(bent.points, ford).place, ford), Tolerance);
    }

    TEST(CurveChangesTests, NewPointLiesBetweenItsNeighbors)
    {
        const NewPoint added = InsertPoint(CreateBrook(), {12.0f, 2.0f});

        EXPECT_EQ(added.point, 2u);
        ASSERT_EQ(added.curve.points.size(), 4u);
        EXPECT_LT(glm::distance(added.curve.points[2], glm::vec2(12.0f, 0.0f)), Tolerance);
        EXPECT_EQ(RemovePoint(added.curve, added.point).points, CreateBrook().points);
    }

    TEST(CurveChangesTests, CurveGrowsAtTheNearerEnd)
    {
        EXPECT_EQ(AppendPoint(CreateBrook(), {30.0f, 5.0f}).point, 3u);

        const NewPoint atStart = AppendPoint(CreateBrook(), {-30.0f, 5.0f});
        EXPECT_EQ(atStart.point, 0u);
        EXPECT_EQ(atStart.curve.points.front(), glm::vec2(-30.0f, 5.0f));
    }

    TEST(CurveChangesTests, WholeCurveMoves)
    {
        const Curve moved = MoveCurve(CreateBrook(), {1.0f, 2.0f});

        EXPECT_EQ(moved.points.front(), glm::vec2(-19.0f, 2.0f));
        EXPECT_EQ(moved.fords.front(), glm::vec2(6.0f, 2.0f));
    }

    TEST(CurveChangesTests, WaterTurnsAround)
    {
        EXPECT_EQ(TurnAround(CreateBrook()).points.front(), glm::vec2(20.0f, 0.0f));
        EXPECT_EQ(TurnAround(TurnAround(CreateBrook())), CreateBrook());
    }

    TEST(CurveChangesTests, MistakesAreFound)
    {
        EXPECT_FALSE(FindCurveMistake(CreateBrook()).has_value());
        EXPECT_TRUE(FindCurveMistake(MovePoint(CreateBrook(), 1, {-19.5f, 0.0f})).has_value());
        EXPECT_TRUE(FindCurveMistake(Curve{.points = {{0.0f, 0.0f}}}).has_value());
    }
}
