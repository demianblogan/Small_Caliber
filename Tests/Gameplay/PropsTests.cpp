#include "Gameplay/Props.h"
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

        // On the ground or a little in it. Only a campfire is lower than the grass and needs bare earth, and only a lookout
        // and a shed are higher than a tank.
        EXPECT_LE(lowest, 0.02f);
        EXPECT_GT(highest, GetParam() == "Campfire" ? 0.4f : 0.8f);
        EXPECT_LT(highest, GetParam() == "Lookout" ? 5.6f : GetParam() == "SawShed" ? 3.6f : 2.7f);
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
        EXPECT_NEAR(drive(PropKind::FallenTrunk), 6.0f - 1.0f - 0.425f, 0.1f);
        EXPECT_NEAR(drive(PropKind::PlankStack), 6.0f - 1.0f - 0.8f, 0.1f);
        EXPECT_NEAR(drive(PropKind::LogCart), 6.0f - 1.0f - 2.4f, 0.1f);
        EXPECT_NEAR(drive(PropKind::SawShed), 12.0f, 0.1f);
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
}
