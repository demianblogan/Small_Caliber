#include "Editor/GroundStroke.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/LevelBuilding.h"
#include "World/GroundMap.h"
#include "World/PaintedGround.h"

#include <glm/vec2.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Editor
{
    namespace
    {
        constexpr glm::vec2 MapSize(60.0f, 40.0f);
        constexpr float Tolerance = 0.01f;

        World::PaintShares Read(const GroundStroke& stroke, glm::vec2 place)
        {
            return World::ReadPaint(stroke.GetImage(), place);
        }
    }

    TEST(GroundStrokeTests, RoundBrushIsPulledAlongALine)
    {
        GroundStroke stroke(nullptr, MapSize, GroundBrush{.material = GroundMaterial::Sand, .radius = 4.0f});

        stroke.Add({-10.0f, 0.0f}, {10.0f, 0.0f});

        EXPECT_NEAR(Read(stroke, {0.0f, 0.0f}).sand, 1.0f, Tolerance);
        EXPECT_NEAR(Read(stroke, {0.0f, 1.8f}).sand, 1.0f, Tolerance);
        EXPECT_NEAR(Read(stroke, {0.0f, 3.0f}).sand, 0.5f, 0.05f); // In the middle of the soft edge
        EXPECT_NEAR(Read(stroke, {0.0f, 4.3f}).sand, 0.0f, Tolerance);
        EXPECT_NEAR(Read(stroke, {13.5f, 3.5f}).sand, 0.0f, Tolerance); // The end is round
        EXPECT_EQ(Read(stroke, {0.0f, 0.0f}).dirt, 0.0f);
    }

    TEST(GroundStrokeTests, SquareBrushHasCorners)
    {
        GroundStroke stroke(nullptr, MapSize,
                            GroundBrush{.shape = BrushShape::Square, .radius = 4.0f, .softnessInPercent = 0});

        stroke.Add({-10.0f, -5.0f}, {10.0f, 5.0f});

        EXPECT_NEAR(Read(stroke, {13.5f, 8.5f}).dirt, 1.0f, Tolerance);
        EXPECT_NEAR(Read(stroke, {-13.5f, -8.5f}).dirt, 1.0f, Tolerance);
        EXPECT_NEAR(Read(stroke, {0.0f, 5.0f}).dirt, 1.0f, Tolerance); // The upper corners lead farther than the side
        EXPECT_NEAR(Read(stroke, {-10.0f, 2.0f}).dirt, 0.0f, Tolerance);
        EXPECT_NEAR(Read(stroke, {14.5f, 5.0f}).dirt, 0.0f, Tolerance);
    }

    TEST(GroundStrokeTests, OnlyAnUnevenEdgeRunsInAndOut)
    {
        const auto findChanges = [](int unevenness)
        {
            GroundStroke stroke(nullptr, MapSize,
                                GroundBrush{.radius = 5.0f, .softnessInPercent = 0, .unevennessInPercent = unevenness});
            stroke.Add({-15.0f, 0.0f}, {15.0f, 0.0f});

            // Along a line near the edge.
            int count = 0;
            for (float x = -14.0f; x < 14.0f; x += 0.25f)
                if (Read(stroke, {x, 4.7f}).dirt < 0.5f)
                    ++count;
            EXPECT_NEAR(Read(stroke, {0.0f, 0.0f}).dirt, 1.0f, Tolerance);

            return count;
        };

        EXPECT_EQ(findChanges(0), 0);
        EXPECT_GT(findChanges(100), 10);
    }

    TEST(GroundStrokeTests, SoftEdgeStaysSoftWhenTheWayIsRepeated)
    {
        GroundStroke stroke(nullptr, MapSize, GroundBrush{.radius = 4.0f});
        stroke.Add({-10.0f, 0.0f}, {10.0f, 0.0f});
        const float once = Read(stroke, {0.0f, 3.0f}).dirt;

        for (int time = 0; time < 5; ++time)
            stroke.Add({10.0f, 0.0f}, {-10.0f, 0.0f});

        EXPECT_FLOAT_EQ(Read(stroke, {0.0f, 3.0f}).dirt, once);
    }

    TEST(GroundStrokeTests, NewPaintReplacesTheOldOne)
    {
        GroundStroke sand(nullptr, MapSize, GroundBrush{.material = GroundMaterial::Sand, .radius = 10.0f});
        sand.Add({0.0f, 0.0f}, {0.0f, 0.0f});

        GroundStroke meadow(World::CreatePaintedGround(sand.GetImage()), MapSize,
                            GroundBrush{.material = GroundMaterial::Meadow, .radius = 2.0f});
        meadow.Add({0.0f, 0.0f}, {0.0f, 0.0f});

        EXPECT_NEAR(Read(meadow, {0.0f, 0.0f}).meadow, 1.0f, Tolerance);
        EXPECT_NEAR(Read(meadow, {0.0f, 0.0f}).sand, 0.0f, Tolerance);
        EXPECT_NEAR(Read(meadow, {3.0f, 0.0f}).sand, 1.0f, Tolerance);
    }

    TEST(GroundStrokeTests, NothingIsPaintedBehindTheMap)
    {
        GroundStroke stroke(nullptr, MapSize, GroundBrush{});

        stroke.Add({200.0f, 0.0f}, {300.0f, 500.0f});

        EXPECT_EQ(World::CreatePaintedGround(stroke.GetImage()), nullptr);
    }

    // So the renderer has nothing to do when the button is released, and the picture does not jump.
    TEST(GroundStrokeTests, RepaintedPartsAreTheSameAsTheWholeMap)
    {
        Gameplay::Level level = CreateNewLevel("Meadow");
        level.roads = {Gameplay::Road{.points = {{-40.0f, 3.0f}, {0.0f, -4.0f}, {40.0f, 6.0f}}}};
        level.patches = {Gameplay::GroundPatch{.kind = Gameplay::PatchKind::Sand, .radii = {12.0f, 7.0f}}};
        level.streams = {Gameplay::Stream{.points = {{5.0f, -50.0f}, {8.0f, 0.0f}, {2.0f, 50.0f}}}};
        World::GroundMap map = Gameplay::CreateGroundMap(level, level.props);

        GroundStroke stroke(nullptr, map.GetSize(), GroundBrush{.material = GroundMaterial::Dirt, .radius = 5.0f});
        for (const glm::vec2 end : {glm::vec2(4.0f, 4.0f), glm::vec2(51.0f, 41.0f)}) // Up to the corner of the map
        {
            const GroundArea area = stroke.Add(end - 9.0f, end);
            auto part = map.CreatePart(area.lowest, area.highest);
            ASSERT_TRUE(part.has_value());
            Gameplay::PaintGround(level, &stroke.GetImage(), level.props, *part);
            map.Replace(*part);
        }
        level.paintedGround = World::CreatePaintedGround(stroke.GetImage());

        EXPECT_TRUE(map.LooksLike(Gameplay::CreateGroundMap(level, level.props)));
        EXPECT_FALSE(map.CreatePart({500.0f, 0.0f}, {510.0f, 10.0f}).has_value());
    }
}
