#include "Editor/GroveChanges.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/Groves.h"
#include "Gameplay/LevelBuilding.h"
#include "Gameplay/LevelFile.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::Grove;
    using Gameplay::GroveContents;
    using Gameplay::GroveKind;
    using Gameplay::Level;
    using Gameplay::LevelItem;

    namespace
    {
        constexpr float Tolerance = 0.011f; // Places are rounded to a centimeter

        // The player stands in the middle.
        Level CreateMeadow()
        {
            Level level = CreateNewLevel("Meadow");
            level.groves = {Grove{.kind = GroveKind::BirchGrove, .place = {-18.0f, 0.0f}, .radii = {8.0f, 6.0f}},
                            Grove{.kind = GroveKind::Rocks, .place = {18.0f, 0.0f}, .radii = {8.0f, 6.0f}}};

            return level;
        }

        World::GroundMap CreateGround(const Level& level)
        {
            return Gameplay::CreateGroundMap(level, Gameplay::CollectProps(level));
        }

        GroveContents Grow(const Level& level)
        {
            return Gameplay::GrowGroves(level, Gameplay::CollectProps(level), CreateGround(level));
        }
    }

    TEST(GroveChangesTests, StrokeReachesAroundBothEnds)
    {
        const Grove grove = CreateGroveStroke({2.0f, 10.0f}, {2.0f, 0.0f}, 3.0f);

        EXPECT_EQ(grove.place, glm::vec2(2.0f, 5.0f));
        EXPECT_FLOAT_EQ(grove.radii.x, 8.0f);
        EXPECT_FLOAT_EQ(grove.radii.y, 3.0f);
        EXPECT_NEAR(grove.headingInDegrees, 90.0f, 0.01f); // Up on the screen
    }

    TEST(GroveChangesTests, StrokeWithoutWayIsRound)
    {
        const Grove grove = CreateGroveStroke({2.0f, 1.0f}, {2.0f, 1.0f}, 3.0f);

        EXPECT_EQ(grove.radii, glm::vec2(3.0f));
        EXPECT_FLOAT_EQ(grove.headingInDegrees, 0.0f);
    }

    TEST(GroveChangesTests, AddedGroveCanBeSaved)
    {
        Grove grove = CreateGroveStroke({-10.0f, 3.0f}, {500.0f, 7.0f}, 0.01f);
        grove.densityInPercent = 60;
        const Level level = AddGrove(CreateMeadow(), grove);

        ASSERT_EQ(level.groves.size(), 3u);
        EXPECT_EQ(level.groves.back().densityInPercent, 60);
        const auto loaded = Gameplay::ParseLevel(Gameplay::ConvertToJSON(level));
        EXPECT_TRUE(loaded.has_value()) << loaded.error();
    }

    TEST(GroveChangesTests, PreviewShowsWhatWillGrow)
    {
        const Level level = CreateMeadow();
        const Grove grove{.kind = GroveKind::FirForest, .place = {-10.0f, 8.0f}, .radii = {9.0f, 5.0f}, .seed = 7};

        const Level preview = GrowNewGrove(level, grove, CreateGround(level));

        const Level changed = AddGrove(level, grove);
        const GroveContents contents = Grow(changed);
        std::vector<Gameplay::PlantPlace> grown;
        for (std::size_t index = 0; index < contents.plants.size(); ++index)
            if (contents.grovesOfPlants[index] == 2)
                grown.push_back(contents.plants[index]);
        ASSERT_GT(grown.size(), 3u);
        ASSERT_EQ(preview.plants.size(), grown.size());
        for (std::size_t index = 0; index < grown.size(); ++index)
        {
            EXPECT_EQ(preview.plants[index].kind, grown[index].kind);
            EXPECT_EQ(preview.plants[index].x, grown[index].x);
            EXPECT_EQ(preview.plants[index].z, grown[index].z);
        }
    }

    TEST(GroveChangesTests, PartsStayWhereTheyHaveGrown)
    {
        const Level level = CreateMeadow();
        const GroveContents before = Grow(level);
        ASSERT_GT(before.plants.size(), 3u);
        ASSERT_GT(before.props.size(), 1u);

        const std::vector<LevelItem> items = CollectItems(level); // The player as well
        const CopiedItems parts = TakeGrovesApart(level, items, CreateGround(level));

        EXPECT_TRUE(parts.level.groves.empty());
        ASSERT_EQ(parts.level.plants.size(), before.plants.size());
        ASSERT_EQ(parts.level.props.size(), before.props.size());
        EXPECT_EQ(parts.copies.size(), 1 + before.plants.size() + before.props.size());
        for (std::size_t index = 0; index < before.plants.size(); ++index)
        {
            EXPECT_EQ(parts.level.plants[index].kind, before.plants[index].kind);
            EXPECT_NEAR(parts.level.plants[index].x, before.plants[index].x, Tolerance);
            EXPECT_NEAR(parts.level.plants[index].z, before.plants[index].z, Tolerance);
        }
    }

    TEST(GroveChangesTests, OtherGrovesStayWhole)
    {
        const Level level = CreateMeadow();
        const std::vector<LevelItem> items{LevelItem{LevelItem::Kind::Grove, 0}};

        const CopiedItems parts = TakeGrovesApart(level, items, CreateGround(level));

        ASSERT_EQ(parts.level.groves.size(), 1u);
        EXPECT_EQ(parts.level.groves.front().kind, GroveKind::Rocks);
        EXPECT_TRUE(parts.level.props.empty());
        for (const LevelItem& item : parts.copies)
            EXPECT_EQ(item.kind, LevelItem::Kind::Plant);
    }
}
