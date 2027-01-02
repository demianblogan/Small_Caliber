#include "Editor/LevelChanges.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <array>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::LevelItem;
    using Kind = Gameplay::LevelItem::Kind;

    namespace
    {
        constexpr float Tolerance = 0.011f; // Places are rounded to a centimeter

        Level CreateLevel()
        {
            Level level;
            level.enemies = {Gameplay::EnemyPlace{.place = {20.0f, 0.0f}}};
            level.plants = {Gameplay::PlantPlace{.kind = Gameplay::PlantKind::Oak, .x = 2.0f, .z = 0.0f},
                            Gameplay::PlantPlace{.kind = Gameplay::PlantKind::Pine, .x = -2.0f, .z = 0.0f},
                            Gameplay::PlantPlace{.kind = Gameplay::PlantKind::Birch, .x = 5.0f, .z = 5.0f}};
            level.props = {Gameplay::PropPlace{.kind = Gameplay::PropKind::Crate, .x = 1.0f, .z = 1.0f},
                           Gameplay::PropPlace{.kind = Gameplay::PropKind::WoodenBridge, .x = 9.0f, .z = 9.0f}};
            level.fences = {Gameplay::FenceRow{.x = 0.0f, .z = 10.0f, .headingInDegrees = 90.0f, .sectionCount = 3}};
            level.groves = {Gameplay::Grove{.place = {-20.0f, 0.0f}, .radii = {8.0f, 4.0f}}};
            level.blocks = {Gameplay::Block{.x = 30.0f, .z = 0.0f}};

            return level;
        }

        void ExpectNear(glm::vec2 place, glm::vec2 expected)
        {
            EXPECT_NEAR(place.x, expected.x, Tolerance);
            EXPECT_NEAR(place.y, expected.y, Tolerance);
        }
    }

    TEST(LevelChangesTests, EveryItemCanBeMoved)
    {
        const Level level = CreateLevel();
        const std::vector<LevelItem> items = CollectItems(level);
        ASSERT_EQ(items.size(), 10u);

        const Level changed = ChangeItems(level, items, ItemChange{.shift = {3.0f, -4.0f}});

        for (const LevelItem& item : items)
        {
            ExpectNear(FindItemMiddle(changed, item), FindItemMiddle(level, item) + glm::vec2(3.0f, -4.0f));
            EXPECT_FALSE(GetItemName(level, item).empty());
        }
    }

    TEST(LevelChangesTests, ThingsTurnTogetherAroundTheirMiddle)
    {
        const Level level = CreateLevel();
        const std::array items{LevelItem{Kind::Plant, 0}, LevelItem{Kind::Plant, 1}};

        const Level changed =
            ChangeItems(level, items, ItemChange{.middle = FindMiddle(level, items), .turnInDegrees = 90.0f});

        // Counter-clockwise from above: the right one goes up on the screen.
        ExpectNear(FindItemMiddle(changed, items[0]), glm::vec2(0.0f, -2.0f));
        ExpectNear(FindItemMiddle(changed, items[1]), glm::vec2(0.0f, 2.0f));
        EXPECT_FLOAT_EQ(changed.plants[0].headingInDegrees, 90.0f);
        EXPECT_FLOAT_EQ(changed.plants[2].x, level.plants[2].x);
    }

    TEST(LevelChangesTests, FenceTurnsAroundItsMiddleAndNotAroundItsFirstPost)
    {
        const Level level = CreateLevel();
        const std::array items{LevelItem{Kind::Fence, 0}};
        const glm::vec2 middle = FindMiddle(level, items);
        ExpectNear(middle, glm::vec2(0.0f, 7.0f));

        const Level changed = ChangeItems(level, items, ItemChange{.middle = middle, .turnInDegrees = -90.0f});

        ExpectNear(FindMiddle(changed, items), middle);
        ExpectNear(glm::vec2(changed.fences[0].x, changed.fences[0].z), glm::vec2(-3.0f, 7.0f));
        EXPECT_FLOAT_EQ(changed.fences[0].headingInDegrees, 0.0f);
    }

    TEST(LevelChangesTests, EveryKindGrowsInItsOwnWay)
    {
        const Level level = CreateLevel();

        const Level changed = ChangeItems(level, CollectItems(level), ItemChange{.growth = 2.0f});

        EXPECT_FLOAT_EQ(changed.plants[0].scale, 2.0f);
        EXPECT_EQ(changed.fences[0].sectionCount, 6);
        EXPECT_FLOAT_EQ(changed.groves[0].radii.x, 16.0f);
        EXPECT_FLOAT_EQ(changed.blocks[0].size.y, 2.0f);
        EXPECT_FLOAT_EQ(changed.props[1].scale, 1.0f); // The way over a bridge has only one size
        EXPECT_FALSE(CanGrow(level, LevelItem{Kind::Player}));
    }

    TEST(LevelChangesTests, NothingLeavesTheLimitsOfALevelFile)
    {
        const Level level = CreateLevel();
        const std::vector<LevelItem> items = CollectItems(level);

        const Level huge =
            ChangeItems(level, items, ItemChange{.shift = glm::vec2(1000.0f), .turnInDegrees = 1000.0f, .growth = 1000.0f});
        const Level tiny = ChangeItems(level, items, ItemChange{.turnInDegrees = -0.01f, .growth = 0.0001f});

        for (const LevelItem& item : items)
            for (const Level* const changed : {&huge, &tiny})
            {
                const ItemPlace place = Gameplay::GetItemPlace(*changed, item);
                EXPECT_LE(place.place.x, Gameplay::MaxLevelReach);
                EXPECT_GE(place.headingInDegrees, 0.0f);
                EXPECT_LT(place.headingInDegrees, 360.0f);
            }
        EXPECT_FLOAT_EQ(huge.plants[0].scale, Gameplay::MaxThingScale);
        EXPECT_FLOAT_EQ(tiny.plants[0].scale, Gameplay::MinThingScale);
        EXPECT_EQ(huge.fences[0].sectionCount, Gameplay::MaxFenceSectionCount);
        EXPECT_EQ(tiny.fences[0].sectionCount, 1);
        EXPECT_FLOAT_EQ(tiny.groves[0].radii.y, Gameplay::MinEllipseRadius);
        EXPECT_FLOAT_EQ(huge.blocks[0].size.x, Gameplay::MaxBlockSize);
    }

    TEST(LevelChangesTests, DeletesTheRightThingsAndKeepsThePlayer)
    {
        const std::array items{LevelItem{Kind::Plant, 0}, LevelItem{Kind::Player}, LevelItem{Kind::Plant, 2},
                               LevelItem{Kind::Fence, 0}};

        const Level changed = DeleteItems(CreateLevel(), items);

        ASSERT_EQ(changed.plants.size(), 1u);
        EXPECT_EQ(changed.plants[0].kind, Gameplay::PlantKind::Pine);
        EXPECT_TRUE(changed.fences.empty());
        EXPECT_EQ(changed.props.size(), 2u);
    }

    TEST(LevelChangesTests, CopiesLieBesideTheOriginals)
    {
        const Level level = CreateLevel();
        const std::array items{LevelItem{Kind::Plant, 0}, LevelItem{Kind::Player}, LevelItem{Kind::Plant, 1},
                               LevelItem{Kind::Grove, 0}};

        const CopiedItems copied = CopyItems(level, items, glm::vec2(1.0f, 2.0f));

        const std::vector<LevelItem> expected{LevelItem{Kind::Plant, 3}, LevelItem{Kind::Plant, 4}, LevelItem{Kind::Grove, 1}};
        EXPECT_EQ(copied.copies, expected);
        EXPECT_EQ(copied.level.plants[3].kind, Gameplay::PlantKind::Oak);
        ExpectNear(FindItemMiddle(copied.level, copied.copies[0]), glm::vec2(3.0f, 2.0f));
        EXPECT_FLOAT_EQ(copied.level.plants[0].x, 2.0f);
    }

    TEST(LevelChangesTests, CopiedThingsCanBePastedIntoAnotherLevel)
    {
        Level source;
        source.playerPlace = {1.0f, 1.0f};
        source.props = {Gameplay::PropPlace{.kind = Gameplay::PropKind::Barrel, .x = 2.0f, .z = 3.0f}};
        const std::vector<LevelItem> items = CollectItems(source);

        const CopiedItems pasted = PasteItems(Level{}, source, items, {10.0f, -5.0f});

        ASSERT_EQ(pasted.copies.size(), 1U); // Without the player
        EXPECT_EQ(Gameplay::GetItemPlace(pasted.level, pasted.copies.front()).place, glm::vec2(12.0f, -2.0f));
        EXPECT_EQ(pasted.level.playerPlace, Level{}.playerPlace);
    }

    TEST(LevelChangesTests, MissionGoesAlongWithItsCrateButNotWithACopy)
    {
        Level level;
        level.props = {Gameplay::PropPlace{.kind = Gameplay::PropKind::SupplyCrate, .x = 2.0f, .z = 3.0f}};
        level.missions = {{.type = Gameplay::MissionType::ReachPlace, .place = {2.0f, 3.0f}},
                          {.type = Gameplay::MissionType::ReachPlace, .place = {2.5f, 3.0f}}};
        const std::array items{LevelItem{Kind::Prop, 0}};

        const Level moved = ChangeItems(level, items, ItemChange{.shift = {1.0f, 1.0f}});
        EXPECT_EQ(moved.missions[0].place, glm::vec2(3.0f, 4.0f));
        EXPECT_EQ(moved.missions[1].place, glm::vec2(2.5f, 3.0f)); // Only near the crate

        EXPECT_EQ(CopyItems(level, items, {1.0f, 1.0f}).level.missions[0].place, glm::vec2(2.0f, 3.0f));
    }

    TEST(LevelChangesTests, TargetsFollowDeletedAndCopiedTanks)
    {
        Level level;
        level.enemies = {Gameplay::EnemyPlace{.id = 1}, Gameplay::EnemyPlace{.id = 2}};
        level.missions = {{.type = Gameplay::MissionType::DestroyTargets, .targets = std::vector{1, 2}}};
        const std::array items{LevelItem{Kind::Enemy, 0}};

        EXPECT_EQ(DeleteItems(level, items).missions[0].targets, std::vector{2});
        EXPECT_FALSE(CopyItems(level, items, {5.0f, 0.0f}).level.enemies[2].id.has_value());
    }
}
