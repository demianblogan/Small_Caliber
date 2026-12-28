#include "Gameplay/Props.h"
#include "Gameplay/TestGround.h"
#include "Physics/PhysicsWorld.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Uses the models of the game, one after another.
    class PropModelTests : public testing::TestWithParam<std::string_view>
    {};

    TEST_P(PropModelTests, StandsOnTheGroundWithCorrectDirections)
    {
        const auto model =
            Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" / std::format("{}.glb", GetParam()));
        ASSERT_TRUE(model.has_value()) << model.error();

        float lowest = 1.0f;
        float highest = 0.0f;
        for (const Renderer::ModelNode& node : model->nodes)
            for (const Renderer::Vertex& vertex : model->meshes[node.mesh.value()].vertices)
            {
                const float height = (node.transform * glm::vec4(vertex.position, 1.0f)).y;
                lowest = std::min(lowest, height);
                highest = std::max(highest, height);
                ASSERT_NEAR(glm::length(vertex.normal), 1.0f, 0.001f);
                ASSERT_NEAR(glm::dot(vertex.normal, glm::vec3(vertex.tangent)), 0.0f, 0.001f);
            }

        // On the ground or a little in it. Only a campfire is lower than the grass and needs bare earth.
        EXPECT_LE(lowest, 0.02f);
        EXPECT_GT(highest, GetParam() == "Campfire" ? 0.4f : 0.8f);
        EXPECT_LT(highest, 2.7f);
    }

    INSTANTIATE_TEST_SUITE_P(AllKinds, PropModelTests, testing::ValuesIn(PropNames),
                             [](const testing::TestParamInfo<std::string_view>& name) { return std::string(name.param); });

    TEST(PropsTests, FenceIsARowOfSectionsWithAPostAtTheEnd)
    {
        std::vector<PropPlace> places;
        AddFence(
            FenceRow{.section = PropKind::PicketFence, .x = 3.0f, .z = 5.0f, .headingInDegrees = 90.0f, .sectionCount = 2},
            places);

        // To the top of the screen, which is -Z.
        ASSERT_EQ(places.size(), 3);
        EXPECT_NEAR(places[0].x, 3.0f, 0.001f);
        EXPECT_NEAR(places[0].z, 4.0f, 0.001f);
        EXPECT_NEAR(places[1].z, 2.0f, 0.001f);
        EXPECT_EQ(places[1].kind, PropKind::PicketFence);
        EXPECT_NEAR(places[2].z, 1.0f, 0.001f);
        EXPECT_EQ(places[2].kind, PropKind::PicketFencePost);
    }

    TEST(PropsTests, HeavyThingsStopAMovingBoxAndLightOnesDoNot)
    {
        constexpr float TickTime = 1.0f / 60.0f;

        // Returns how far the box gets on its way to the top.
        const auto drive = [](PropKind kind)
        {
            entt::registry registry;
            Physics::PhysicsWorld physics;
            const std::array places{PropPlace{.kind = kind, .z = -6.0f}};
            AddProps(registry, physics, PropModels{}, places, World::GroundMap(glm::vec2(8.0f)));

            const Physics::BodyHandle box = physics.AddMovingBox(Physics::Box{.size = glm::vec2(2.0f)});
            for (int tick = 0; tick < 120; ++tick)
            {
                physics.SetMovement(box, glm::vec3(0.0f, 0.0f, -6.0f), 0.0f);
                physics.Step(TickTime);
            }

            return -physics.GetState(box).position.z;
        };

        EXPECT_NEAR(drive(PropKind::Boulder), 6.0f - 1.0f - GetFootprint(PropKind::Boulder).front().radius, 0.1f);
        EXPECT_NEAR(drive(PropKind::ArmyTent), 6.0f - 1.0f - 2.7f, 0.1f);
        EXPECT_NEAR(drive(PropKind::SandbagArc), 6.0f - 1.0f - 0.9f - 0.275f, 0.1f); // Its front looks to the box
        EXPECT_NEAR(drive(PropKind::Crate), 12.0f, 0.1f);
        EXPECT_NEAR(drive(PropKind::RailFence), 12.0f, 0.1f);
    }

    TEST(PropsTests, OnlyTheRailingsOfABridgeStopAMovingBox)
    {
        // Returns how far the box gets on its way to the right.
        const auto drive = [](float headingInDegrees)
        {
            entt::registry registry;
            Physics::PhysicsWorld physics;
            const std::array places{
                PropPlace{.kind = PropKind::WoodenBridge, .x = 9.0f, .headingInDegrees = headingInDegrees}};
            AddProps(registry, physics, PropModels{}, places, World::GroundMap(glm::vec2(8.0f)));

            const Physics::BodyHandle box = physics.AddMovingBox(Physics::Box{.size = glm::vec2(3.0f)});
            for (int tick = 0; tick < 180; ++tick)
            {
                physics.SetMovement(box, glm::vec3(6.0f, 0.0f, 0.0f), 0.0f);
                physics.Step(1.0f / 60.0f);
            }

            return physics.GetState(box).position.x;
        };

        EXPECT_NEAR(drive(0.0f), 18.0f, 0.1f);
        EXPECT_NEAR(drive(90.0f), 9.0f - 2.55f - 1.5f, 0.1f);
    }

    // From the middle of the thing to its farthest corner, at least that of a post.
    float CalculateReach(const PropPlace& prop)
    {
        float reach = 0.2f;
        for (const FootprintPart& part : GetFootprint(prop.kind))
            reach = std::max(reach, (glm::length(part.middle) + part.radius + glm::length(part.size) * 0.5f) * prop.scale);

        return reach;
    }

    TEST(TestGroundPropsTests, StandInsideOfTheLevelAndNotInOtherThings)
    {
        for (const PropPlace& prop : GetTestGroundProps())
        {
            const glm::vec2 place(prop.x, prop.z);
            EXPECT_LT(std::abs(prop.x), TestGroundSize.width * 0.5f);
            // The brook goes on behind the border, and so do its low stones.
            if (prop.scale >= MinObstacleScale)
                EXPECT_LT(std::abs(prop.z), TestGroundSize.depth * 0.5f);
            EXPECT_GT(glm::length(place), 5.0f); // The player starts in the middle

            const float radius = CalculateReach(prop);
            for (const PlantPlace& plant : GetTestGroundPlants())
                EXPECT_GT(glm::distance(place, glm::vec2(plant.x, plant.z)), radius + 0.8f) << prop.x << ", " << prop.z;

            for (const Block& block : GetTestGroundBlocks())
            {
                // Into the directions of the block, which may be turned.
                const float heading = glm::radians(block.headingInDegrees);
                const glm::vec2 way = place - glm::vec2(block.x, block.z);
                const glm::vec2 turned(way.x * std::cos(heading) - way.y * std::sin(heading),
                                       way.x * std::sin(heading) + way.y * std::cos(heading));
                const glm::vec2 outside = glm::abs(turned) - glm::vec2(block.size.x, block.size.z) * 0.5f;
                EXPECT_GT(std::max(outside.x, outside.y), radius) << prop.x << ", " << prop.z;
            }
        }
    }
}
