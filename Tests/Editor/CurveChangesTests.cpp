#include "Editor/CurveChanges.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/LevelCheck.h"
#include "Gameplay/LevelFile.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cmath>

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

    TEST(CurveChangesTests, BridgeLiesAcrossTheWater)
    {
        const Curve river = ChangeKind(CreateBrook(), CurveKind::River);

        const BridgePlace bridge = FindCrossing(CreateNewLevel("Meadow"), river, {3.0f, 2.0f});

        EXPECT_LT(glm::distance(bridge.place, glm::vec2(3.0f, 0.0f)), Tolerance);
        EXPECT_NEAR(std::abs(bridge.headingInDegrees), 90.0f, 0.1f);
    }

    TEST(CurveChangesTests, RoadLeadsOverTheBridge)
    {
        const Curve river = ChangeKind(CreateBrook(), CurveKind::River);
        Curve road = CreateRoad();
        road.points = {{-3.0f, 15.0f}, {3.0f, -15.0f}};

        const BridgePlace bridge = FindCrossing(AddCurve(CreateNewLevel("Meadow"), road).level, river, {1.5f, 1.0f});

        EXPECT_LT(glm::distance(bridge.place, glm::vec2(0.0f, 0.0f)), 0.3f);
        EXPECT_NEAR(bridge.headingInDegrees, 78.7f, 0.2f); // Up on the screen and a little to the right
    }

    TEST(CurveChangesTests, BridgeGoesAlongWithTheRiver)
    {
        Curve river = ChangeKind(CreateBrook(), CurveKind::River);
        river.bridges = {BridgePlace{.place = {-10.0f, 0.0f}, .headingInDegrees = 80.0f}};
        ChangedCurve added = AddCurve(CreateNewLevel("Meadow"), river);
        ASSERT_EQ(added.level.props.size(), 1u);
        EXPECT_EQ(GetCurve(added.level, added.id), river);

        // Down to the right.
        Curve turned = river;
        turned.points = {{-20.0f, 0.0f}, {20.0f, 0.0f}};
        turned = MovePoint(turned, 1, {20.0f, 40.0f});
        EXPECT_NEAR(turned.bridges.front().headingInDegrees, 35.0f, 0.2f);
        added = ReplaceCurve(added.level, added.id, turned);
        ASSERT_EQ(added.level.props.size(), 1u);
        EXPECT_EQ(GetCurve(added.level, added.id), turned);

        EXPECT_TRUE(RemoveCurve(added.level, added.id).props.empty());
        EXPECT_TRUE(ReplaceCurve(added.level, added.id, ChangeKind(turned, CurveKind::Road)).level.props.empty());
    }

    TEST(CurveChangesTests, BridgeOfAnotherRiverStays)
    {
        Curve first = ChangeKind(CreateBrook(), CurveKind::River);
        first.bridges = {BridgePlace{.place = {0.0f, 0.0f}, .headingInDegrees = 90.0f}};
        const Curve second = MoveCurve(ChangeKind(CreateBrook(), CurveKind::River), {0.0f, 15.0f});
        const ChangedCurve added = AddCurve(AddCurve(CreateNewLevel("Meadow"), first).level, second);

        EXPECT_TRUE(GetCurve(added.level, added.id).bridges.empty());
        EXPECT_EQ(RemoveCurve(added.level, added.id).props.size(), 1u);
    }

    TEST(CurveChangesTests, WideRiverHasNoBridge)
    {
        Curve river = ChangeKind(CreateBrook(), CurveKind::River);
        river.width = MaxBridgedWidth + 1.0f;
        EXPECT_FALSE(FindCurveMistake(river).has_value());

        river.bridges = {BridgePlace{}};
        EXPECT_TRUE(FindCurveMistake(river).has_value());
    }

    TEST(CurveChangesTests, LongestBridgeStillReachesBothBanks)
    {
        Curve river = ChangeKind(CreateBrook(), CurveKind::River);
        river.points = {{-60.0f, 0.0f}, {60.0f, 0.0f}};
        river.width = MaxBridgedWidth;
        Curve road = CreateRoad();
        road.points = {{-15.0f, 15.0f}, {15.0f, -15.0f}}; // More slanting than the bridge may lie
        Level level = AddCurve(CreateNewLevel("Meadow"), road).level;
        level.playerPlace = {0.0f, 14.0f};
        level.enemies = {Gameplay::EnemyPlace{.place = {0.0f, -14.0f}}};
        EXPECT_FALSE(Gameplay::CheckLevel(AddCurve(level, river).level).empty());

        river.bridges = {FindCrossing(level, river, {0.0f, 0.0f})};

        EXPECT_NEAR(river.bridges.front().headingInDegrees, 70.0f, 0.2f);
        EXPECT_TRUE(Gameplay::CheckLevel(AddCurve(level, river).level).empty());
    }

    TEST(CurveChangesTests, MistakesAreFound)
    {
        EXPECT_FALSE(FindCurveMistake(CreateBrook()).has_value());
        EXPECT_TRUE(FindCurveMistake(MovePoint(CreateBrook(), 1, {-19.5f, 0.0f})).has_value());
        EXPECT_TRUE(FindCurveMistake(Curve{.points = {{0.0f, 0.0f}}}).has_value());
    }
}
