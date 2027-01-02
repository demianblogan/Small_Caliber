#include "Gameplay/Plants.h"
#include "Renderer/ModelData.h"

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <utility>

namespace SmallCaliber::Gameplay
{
    // Uses the models of the game, one after another.
    class PlantModelTests : public testing::TestWithParam<PlantKind>
    {
    protected:
        void SetUp() override
        {
            auto model = Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" /
                                             std::format("{}.glb", PlantNames[std::to_underlying(GetParam())]));
            ASSERT_TRUE(model.has_value()) << model.error();

            m_model = std::move(*model);
        }

        Renderer::ModelData m_model;
    };

    TEST_P(PlantModelTests, OnlyTreesHaveATrunk)
    {
        const bool hasTrunk = std::ranges::contains(m_model.nodes, "Trunk", &Renderer::ModelNode::name);

        EXPECT_TRUE(std::ranges::contains(m_model.nodes, "Crown", &Renderer::ModelNode::name));
        EXPECT_EQ(hasTrunk, GetParam() <= PlantKind::Spruce);
    }

    TEST_P(PlantModelTests, StandsOnTheGround)
    {
        float highest = 0.0f;
        for (const Renderer::MeshData& mesh : m_model.meshes)
            for (const Renderer::Vertex& vertex : mesh.vertices)
            {
                EXPECT_GT(vertex.position.y, -0.5f);
                highest = std::max(highest, vertex.position.y);
            }

        const bool isBush = GetParam() >= PlantKind::Hazel;
        EXPECT_GT(highest, isBush ? 0.7f : 3.0f);
        EXPECT_LT(highest, isBush ? 2.0f : 7.5f);
    }

    // One broken number would become a black spot in the picture.
    TEST_P(PlantModelTests, DirectionsHaveTheRightLength)
    {
        for (const Renderer::MeshData& mesh : m_model.meshes)
            for (const Renderer::Vertex& vertex : mesh.vertices)
            {
                ASSERT_NEAR(glm::length(vertex.normal), 1.0f, 0.001f);
                ASSERT_NEAR(glm::length(glm::vec3(vertex.tangent)), 1.0f, 0.001f);
                ASSERT_NEAR(glm::dot(vertex.normal, glm::vec3(vertex.tangent)), 0.0f, 0.001f);
            }
    }

    INSTANTIATE_TEST_SUITE_P(AllKinds, PlantModelTests,
                             testing::Values(PlantKind::Oak, PlantKind::Pine, PlantKind::Birch, PlantKind::Spruce,
                                             PlantKind::Hazel, PlantKind::DogRose, PlantKind::Juniper, PlantKind::Elder,
                                             PlantKind::Heather),
                             [](const testing::TestParamInfo<PlantKind>& kind)
                             { return std::string(PlantNames[std::to_underlying(kind.param)]); });
}
