#include "Gameplay/LevelItems.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <optional>

namespace SmallCaliber::Gameplay
{
    using Kind = LevelItem::Kind;

    namespace
    {
        constexpr glm::vec3 Down(0.0f, -1.0f, 0.0f);

        entt::entity AddThing(entt::registry& registry, const LevelItem& item, const glm::vec3& position,
                              const glm::vec3& halfSize, float headingInDegrees = 0.0f)
        {
            const World::Placement placement{.position = position, .heading = glm::radians(headingInDegrees)};
            const entt::entity thing = registry.create();
            registry.emplace<World::Placement>(thing, placement);
            registry.emplace<ItemPart>(thing,
                                       ItemPart{.item = item,
                                                .bounds = {.lowest = glm::vec3(-halfSize.x, 0.0f, -halfSize.z),
                                                           .highest = glm::vec3(halfSize.x, halfSize.y * 2.0f, halfSize.z)},
                                                .start = placement});

            return thing;
        }
    }

    TEST(LevelItemsTests, RayFindsOnlyWhatItHits)
    {
        entt::registry registry;
        const LevelItem wall{Kind::Prop, 3};
        AddThing(registry, wall, glm::vec3(5.0f, 0.0f, 0.0f), glm::vec3(2.0f, 1.0f, 0.4f), 90.0f);

        // The wall is turned and reaches along Z now.
        EXPECT_EQ(FindItemOnRay(registry, glm::vec3(5.0f, 10.0f, 1.8f), Down), std::optional(wall));
        EXPECT_FALSE(FindItemOnRay(registry, glm::vec3(6.8f, 10.0f, 0.0f), Down).has_value());
        EXPECT_FALSE(FindItemOnRay(registry, glm::vec3(5.0f, 10.0f, 0.0f), -Down).has_value());
    }

    TEST(LevelItemsTests, SmallThingInFrontOfALargeOneCanBeReached)
    {
        entt::registry registry;
        const LevelItem tree{Kind::Plant, 0};
        const LevelItem crate{Kind::Prop, 0};
        AddThing(registry, tree, glm::vec3(0.0f), glm::vec3(3.0f));
        AddThing(registry, crate, glm::vec3(2.0f, 0.0f, 0.0f), glm::vec3(0.5f));

        EXPECT_EQ(FindItemOnRay(registry, glm::vec3(2.0f, 10.0f, 0.0f), Down), std::optional(crate));
        EXPECT_EQ(FindItemOnRay(registry, glm::vec3(0.2f, 10.0f, 0.0f), Down), std::optional(tree));
    }

    TEST(LevelItemsTests, AllPartsOfAnItemMoveAndTurnTogetherAndComeBack)
    {
        entt::registry registry;
        const LevelItem grove{Kind::Grove, 0};
        const entt::entity first = AddThing(registry, grove, glm::vec3(12.0f, -0.2f, 0.0f), glm::vec3(1.0f));
        const entt::entity other = AddThing(registry, LevelItem{Kind::Grove, 1}, glm::vec3(1.0f), glm::vec3(1.0f));
        const ItemPlace built{.place = {10.0f, 0.0f}};

        ShowItemAt(registry, grove, built, ItemPlace{.place = {20.0f, 5.0f}, .headingInDegrees = 90.0f, .scale = 2.0f});

        const World::Placement& placement = registry.get<World::Placement>(first);
        EXPECT_NEAR(placement.position.x, 20.0f, 0.001f);
        EXPECT_NEAR(placement.position.y, -0.2f, 0.001f);
        EXPECT_NEAR(placement.position.z, 3.0f, 0.001f);
        EXPECT_NEAR(placement.heading, glm::radians(90.0f), 0.001f);
        EXPECT_NEAR(placement.scale.x, 2.0f, 0.001f);
        EXPECT_FLOAT_EQ(registry.get<World::Placement>(other).position.x, 1.0f);

        ShowItemAt(registry, grove, built, built);
        EXPECT_FLOAT_EQ(placement.position.x, 12.0f);
        EXPECT_FLOAT_EQ(placement.scale.x, 1.0f);
    }

    TEST(LevelItemsTests, OutlineLiesOnTheGround)
    {
        entt::registry registry;
        const LevelItem crate{Kind::Prop, 0};
        AddThing(registry, crate, glm::vec3(4.0f, 0.5f, 0.0f), glm::vec3(1.0f, 1.0f, 2.0f));

        const auto outlines = FindItemOutlines(registry, crate);

        ASSERT_EQ(outlines.size(), 1u);
        EXPECT_FLOAT_EQ(outlines[0][0].x, 3.0f);
        EXPECT_FLOAT_EQ(outlines[0][0].y, 0.0f);
        EXPECT_FLOAT_EQ(outlines[0][2].z, 2.0f);
    }
}
