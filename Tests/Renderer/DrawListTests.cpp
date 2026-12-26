#include "Renderer/DrawList.h"

#include <glm/ext/matrix_transform.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    namespace
    {
        glm::mat4 Move(float x)
        {
            return glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, 0.0f));
        }

        // Model 0 is a hull with two wheels that share a mesh, model 1 is a single block.
        const std::vector<std::vector<ModelNode>> Models{
            {
                ModelNode{.name = "Hull", .parent = std::nullopt, .transform = Move(10.0f), .mesh = 0},
                ModelNode{.name = "Wheel1", .parent = 0, .transform = Move(1.0f), .mesh = 1},
                ModelNode{.name = "Wheel2", .parent = 0, .transform = Move(2.0f), .mesh = 1},
            },
            {ModelNode{.name = "Block", .parent = std::nullopt, .mesh = 0}},
        };

        // The picture has the same axes as the world.
        constexpr glm::mat4 NoCamera(1.0f);

        float GetPreviousX(const DrawList& drawList, std::size_t instance)
        {
            return drawList.instances.at(instance).previousPicture[3].x;
        }

        float GetX(const DrawList& drawList, std::size_t instance)
        {
            return drawList.instances.at(instance).world[3].x;
        }
    }

    TEST(DrawListTests, EqualMeshesAreDrawnTogether)
    {
        const Scene scene{.objects = {SceneObject{.model = {0}}, SceneObject{.model = {1}},
                                      SceneObject{.model = {0}, .transform = Move(100.0f), .paintColor = glm::vec3(0.5f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, NoCamera, drawList);

        // Two hulls, four wheels, one block.
        ASSERT_EQ(drawList.batches.size(), 3);
        EXPECT_EQ(drawList.batches[0].instanceCount, 2);
        EXPECT_EQ(drawList.batches[1].instanceCount, 4);
        EXPECT_EQ(drawList.batches[2].instanceCount, 1);
        EXPECT_EQ(drawList.batches[1].mesh, 1);
        EXPECT_EQ(drawList.batches[2].model, 1);
        ASSERT_EQ(drawList.instances.size(), 7);

        // The wheels of the first tank come first. Every wheel moves together with its hull.
        const std::uint32_t firstWheel = drawList.batches[1].firstInstance;
        EXPECT_FLOAT_EQ(GetX(drawList, firstWheel), 11.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, firstWheel + 1), 12.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, firstWheel + 2), 111.0f);
        EXPECT_EQ(drawList.instances[firstWheel + 2].paintColor, glm::vec3(0.5f));
    }

    TEST(DrawListTests, PoseReplacesThePlacesOfTheNodes)
    {
        // The first matrix belongs to something else.
        const Scene scene{.objects = {SceneObject{.model = {0}, .firstNodeTransform = 1}},
                          .nodeTransforms = {Move(-1.0f), Move(20.0f), Move(3.0f), Move(4.0f)}};
        DrawList drawList;
        BuildDrawList(scene, Models, NoCamera, drawList);

        ASSERT_EQ(drawList.instances.size(), 3);
        EXPECT_FLOAT_EQ(GetX(drawList, 0), 20.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, 1), 23.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, 2), 24.0f);
    }

    TEST(DrawListTests, CopiesThatThrowShadowsComeFirst)
    {
        const Scene scene{.objects = {SceneObject{.model = {1}, .transform = Move(1.0f), .isThrowingShadow = false},
                                      SceneObject{.model = {1}, .transform = Move(2.0f)},
                                      SceneObject{.model = {1}, .transform = Move(3.0f), .isThrowingShadow = false},
                                      SceneObject{.model = {1}, .transform = Move(4.0f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, NoCamera, drawList);

        ASSERT_EQ(drawList.batches.size(), 1);
        EXPECT_EQ(drawList.batches[0].instanceCount, 4);
        EXPECT_EQ(drawList.batches[0].shadowInstanceCount, 2);
        ASSERT_EQ(drawList.instances.size(), 4);
        EXPECT_FLOAT_EQ(GetX(drawList, 0), 2.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, 1), 4.0f);
    }

    TEST(DrawListTests, PreviousPlacesAreRemembered)
    {
        Scene scene{.objects = {SceneObject{.model = {1}, .id = 5, .transform = Move(1.0f)},
                                SceneObject{.model = {1}, .id = 6, .transform = Move(2.0f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, NoCamera, drawList);

        // Nothing is known about the time before the first frame, so nothing moves.
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), 1.0f);

        // The first object is gone, the second one has moved, and there is a new one.
        scene.objects = {SceneObject{.model = {1}, .id = 7, .transform = Move(9.0f)},
                         SceneObject{.model = {1}, .id = 6, .transform = Move(3.0f)}};
        BuildDrawList(scene, Models, NoCamera, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), 9.0f);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 2.0f);

        // Only the last frame counts.
        BuildDrawList(scene, Models, NoCamera, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 3.0f);
    }

    TEST(DrawListTests, PartsOfAnObjectMoveByThemselves)
    {
        Scene scene{
            .objects = {SceneObject{.model = {1}, .id = 1}, SceneObject{.model = {0}, .id = 2, .firstNodeTransform = 0}},
            .nodeTransforms = {Move(20.0f), Move(3.0f), Move(4.0f)}};
        DrawList drawList;
        BuildDrawList(scene, Models, NoCamera, drawList);
        scene.nodeTransforms[2] = Move(5.0f);
        BuildDrawList(scene, Models, NoCamera, drawList);

        // The hull, two wheels, then the block.
        ASSERT_EQ(drawList.instances.size(), 4);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 23.0f);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 2), 24.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, 2), 25.0f);
    }

    TEST(DrawListTests, MovementOfTheCameraIsSeenOnThingsThatStandStill)
    {
        const Scene scene{.objects = {SceneObject{.model = {1}, .transform = Move(1.0f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, Move(-4.0f), drawList);

        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), -3.0f);
    }

    TEST(DrawListTests, EmptySceneDrawsNothing)
    {
        DrawList drawList{.instances = std::vector<InstanceData>(5), .batches = std::vector<DrawBatch>(5)};
        BuildDrawList(Scene{}, Models, NoCamera, drawList);

        EXPECT_TRUE(drawList.instances.empty());
        EXPECT_TRUE(drawList.batches.empty());
    }
}
