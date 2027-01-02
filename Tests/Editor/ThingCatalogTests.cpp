#include "Editor/LevelChanges.h"
#include "Editor/LevelFiles.h"
#include "Editor/ThingCatalog.h"
#include "Gameplay/LevelFile.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::FenceRow;
    using Gameplay::ItemPlace;
    using Gameplay::Level;
    using Gameplay::PropKind;

    namespace
    {
        constexpr float Tolerance = 0.02f; // Places are rounded to a centimeter
    }

    TEST(ThingCatalogTests, EveryKindIsThereOnceExceptThePosts)
    {
        std::vector<std::string_view> names;
        for (const ThingGroup& group : GetThingGroups())
            for (const ThingKind& kind : group.kinds)
                names.push_back(GetThingName(kind));

        constexpr std::size_t PostCount = 2;
        EXPECT_EQ(names.size(), Gameplay::PlantNames.size() + Gameplay::PropNames.size() - PostCount +
                                    Gameplay::EnemyNames.size() + Gameplay::GroveNames.size());
        std::ranges::sort(names);
        EXPECT_TRUE(std::ranges::adjacent_find(names) == names.end());
    }

    TEST(ThingCatalogTests, EveryThingCanBeAddedAndSaved)
    {
        for (const ThingGroup& group : GetThingGroups())
            for (const ThingKind& kind : group.kinds)
            {
                const Level empty = CreateNewLevel("Meadow");
                const Level level =
                    AddThing(empty, kind, ItemPlace{.place = {3.0f, -4.0f}, .headingInDegrees = 370.0f, .scale = 1.05f});

                const std::vector<Gameplay::LevelItem> items = CollectItems(level);
                ASSERT_EQ(items.size(), CollectItems(empty).size() + 1) << GetThingName(kind);
                EXPECT_EQ(GetItemName(level, items.back()), GetThingName(kind));
                const ItemPlace place = Gameplay::GetItemPlace(level, items.back());
                EXPECT_EQ(place.place, glm::vec2(3.0f, -4.0f));
                EXPECT_NEAR(place.headingInDegrees, 10.0f, 0.1f);
                EXPECT_FLOAT_EQ(place.scale, HasSizes(kind) ? 1.05f : 1.0f) << GetThingName(kind);

                const auto loaded = Gameplay::ParseLevel(Gameplay::ConvertToJSON(level));
                EXPECT_TRUE(loaded.has_value()) << loaded.error();
            }
    }

    TEST(ThingCatalogTests, FenceLeadsToTheMouseInWholeSections)
    {
        const FenceRow row = CreateFenceRow(PropKind::RailFence, {1.0f, 2.0f}, {1.0f, -5.3f}, std::nullopt);

        EXPECT_EQ(row.sectionCount, 4);
        EXPECT_NEAR(row.headingInDegrees, 90.0f, 0.01f); // Up on the screen
        EXPECT_NEAR(glm::distance(FindFenceEnd(row), glm::vec2(1.0f, -6.0f)), 0.0f, Tolerance);
        EXPECT_EQ(CreateFenceRow(PropKind::RailFence, {0.0f, 0.0f}, {0.0f, 0.0f}, std::nullopt).sectionCount, 1);
    }

    TEST(ThingCatalogTests, FenceTakesRoundAngles)
    {
        const FenceRow row = CreateFenceRow(PropKind::PicketFence, {0.0f, 0.0f}, {10.0f, -1.5f}, 15.0f);

        EXPECT_FLOAT_EQ(row.headingInDegrees, 15.0f);
        EXPECT_EQ(row.sectionCount, 5);
    }

    TEST(ThingCatalogTests, NextFenceBeginsAtTheClosestPost)
    {
        Level level = AddFence(Level{}, FenceRow{.section = PropKind::RailFence, .sectionCount = 3});
        level = AddFence(level, FenceRow{.section = PropKind::RailFence, .x = 7.0f, .z = 0.0f, .sectionCount = 1});

        EXPECT_EQ(FindFencePost(level, {6.2f, 0.1f}, 0.8f), glm::vec2(6.0f, 0.0f));
        EXPECT_EQ(FindFencePost(level, {6.8f, 0.1f}, 0.8f), glm::vec2(7.0f, 0.0f));
        EXPECT_FALSE(FindFencePost(level, {3.0f, 0.0f}, 0.8f).has_value());
    }

    TEST(ThingCatalogTests, NamesAreShownAsOrdinaryWords)
    {
        EXPECT_EQ(CreateShownName("DogRose"), "Dog rose");
        EXPECT_EQ(CreateShownName("Oak"), "Oak");
    }
}
