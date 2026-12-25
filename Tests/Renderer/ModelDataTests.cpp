#include "Core/Files/BinaryFile.h"
#include "Renderer/ModelData.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    namespace
    {
        const std::filesystem::path TankPath = std::filesystem::path(ASSETS_DIRECTORY) / "Models" / "PlayerTank.glb";

        const ModelNode* FindNode(const ModelData& model, std::string_view name)
        {
            const auto node = std::ranges::find(model.nodes, name, &ModelNode::name);

            return node != model.nodes.end() ? &*node : nullptr;
        }
    }

    // The game moves these parts by their names.
    TEST(ModelDataTests, PlayerTankHasItsMovingParts)
    {
        const auto tank = LoadModel(TankPath);
        ASSERT_TRUE(tank.has_value()) << tank.error();

        for (const std::string_view name :
             {"Hull", "Turret", "Barrel", "TrackLeft", "TrackRight", "WheelLeft1", "WheelRight7"})
        {
            const ModelNode* node = FindNode(*tank, name);
            ASSERT_NE(node, nullptr) << name;
            ASSERT_TRUE(node->mesh.has_value()) << name;
            EXPECT_LT(*node->mesh, tank->meshes.size());
        }

        const ModelNode* barrel = FindNode(*tank, "Barrel");
        ASSERT_TRUE(barrel->parent.has_value());
        EXPECT_EQ(tank->nodes[*barrel->parent].name, "Turret");

        // The front is -Z, so the barrel is there, and the turret turns around a vertical axis in the middle.
        EXPECT_LT(barrel->transform[3].z, 0.0f);
        EXPECT_NEAR(FindNode(*tank, "Turret")->transform[3].x, 0.0f, 0.001f);

        // Wheels of one kind share their mesh.
        EXPECT_EQ(FindNode(*tank, "WheelLeft1")->mesh, FindNode(*tank, "WheelLeft2")->mesh);
    }

    TEST(ModelDataTests, ParentsComeBeforeTheirChildren)
    {
        const auto tank = LoadModel(TankPath);
        ASSERT_TRUE(tank.has_value()) << tank.error();

        for (std::size_t index = 0; index < tank->nodes.size(); ++index)
            if (tank->nodes[index].parent.has_value())
                EXPECT_LT(*tank->nodes[index].parent, index);
    }

    TEST(ModelDataTests, VerticesAreCompleteForTheLight)
    {
        const auto tank = LoadModel(TankPath);
        ASSERT_TRUE(tank.has_value()) << tank.error();

        for (const MeshData& mesh : tank->meshes)
        {
            EXPECT_EQ(mesh.indices.size() % 3, 0);
            const bool areComplete =
                std::ranges::all_of(mesh.vertices,
                                    [](const Vertex& vertex)
                                    {
                                        return std::abs(glm::length(vertex.normal) - 1.0f) < 0.01f &&
                                               std::abs(glm::length(glm::vec3(vertex.tangent)) - 1.0f) < 0.01f &&
                                               std::abs(vertex.tangent.w) == 1.0f;
                                    });
            EXPECT_TRUE(areComplete);
        }

        EXPECT_EQ(tank->colorImage.width, 2048);
        EXPECT_EQ(tank->normalImage.width, 1024);
    }

    TEST(ModelDataTests, BrokenFilesAreReported)
    {
        EXPECT_FALSE(ParseModel({}).has_value());
        EXPECT_FALSE(ParseModel(std::as_bytes(std::span("not a model"))).has_value());
        EXPECT_FALSE(LoadModel("Missing.glb").has_value());

        // Half of a real file, as after a download that was stopped.
        const auto file = Core::ReadBinaryFile(TankPath);
        ASSERT_TRUE(file.has_value());
        EXPECT_FALSE(ParseModel(std::span(*file).first(file->size() / 2)).has_value());
    }
}
