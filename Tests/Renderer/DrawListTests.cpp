#include "Renderer/DrawList.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    namespace
    {
        glm::mat4 Move(float x)
        {
            return glm::translate(glm::mat4(1.0f), glm::vec3(x, 0.0f, 0.0f));
        }

        // A mesh with one point has no size.
        ModelParts CreateParts(std::vector<ModelNode> nodes, std::size_t meshCount)
        {
            return CollectModelParts(
                ModelData{.nodes = std::move(nodes), .meshes = std::vector(meshCount, MeshData{.vertices = {Vertex{}}})});
        }

        // Model 0 is a hull with two wheels that share a mesh, model 1 is a single block.
        const std::vector<ModelParts> Models{
            CreateParts({ModelNode{.name = "Hull", .parent = std::nullopt, .transform = Move(10.0f), .mesh = 0},
                         ModelNode{.name = "Wheel1", .parent = 0, .transform = Move(1.0f), .mesh = 1},
                         ModelNode{.name = "Wheel2", .parent = 0, .transform = Move(2.0f), .mesh = 1}},
                        2),
            CreateParts({ModelNode{.name = "Block", .parent = std::nullopt, .mesh = 0}}, 1),
        };

        // A picture with the same axes as the world that shows everything up to this distance from the middle.
        glm::mat4 ShowUpTo(float distance)
        {
            return glm::scale(glm::mat4(1.0f), glm::vec3(1.0f / distance));
        }

        // The camera and the sun see everything.
        constexpr float WholeWorld = 1024.0f;
        const DrawListViews SeeAll{.camera = ShowUpTo(WholeWorld), .sun = ShowUpTo(WholeWorld)};

        // The place in the previous picture, as far from its middle as in the world.
        float GetPreviousX(const DrawList& drawList, std::size_t instance, float shownDistance = WholeWorld)
        {
            return drawList.instances.at(instance).previousPicture[3].x * shownDistance;
        }

        float GetX(const DrawList& drawList, std::size_t instance)
        {
            return drawList.instances.at(instance).world[3].x;
        }
    }

    TEST(DrawListTests, CopyKnowsItsNodeAndTheMarksOfItsObject)
    {
        const Scene scene{.objects = {SceneObject{.model = {0}, .burn = 0.5f, .firstHitMark = 3, .hitMarkCount = 2}}};
        DrawList drawList;
        BuildDrawList(scene, Models, SeeAll, drawList);

        ASSERT_EQ(drawList.instances.size(), 3);
        EXPECT_EQ(drawList.instances[0].node, 0);
        EXPECT_EQ(drawList.instances[2].node, 2);
        EXPECT_EQ(drawList.instances[2].firstHitMark, 3);
        EXPECT_EQ(drawList.instances[2].hitMarkCount, 2);
        EXPECT_FLOAT_EQ(drawList.instances[2].burn, 0.5f);
    }

    TEST(DrawListTests, EqualMeshesAreDrawnTogether)
    {
        const Scene scene{.objects = {SceneObject{.model = {0}}, SceneObject{.model = {1}},
                                      SceneObject{.model = {0}, .transform = Move(100.0f), .paintColor = glm::vec3(0.5f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, SeeAll, drawList);

        // Two hulls, four wheels, one block.
        ASSERT_EQ(drawList.batches.size(), 3);
        EXPECT_EQ(drawList.batches[0].seenByCamera.count, 2);
        EXPECT_EQ(drawList.batches[1].seenByCamera.count, 4);
        EXPECT_EQ(drawList.batches[2].seenByCamera.count, 1);
        EXPECT_EQ(drawList.batches[1].mesh, 1);
        EXPECT_EQ(drawList.batches[2].model, 1);
        ASSERT_EQ(drawList.instances.size(), 7);

        // The wheels of the first tank come first. Every wheel moves together with its hull.
        const std::uint32_t firstWheel = drawList.batches[1].seenByCamera.first;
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
        BuildDrawList(scene, Models, SeeAll, drawList);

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
        BuildDrawList(scene, Models, SeeAll, drawList);

        ASSERT_EQ(drawList.batches.size(), 1);
        EXPECT_EQ(drawList.batches[0].seenByCamera.count, 4);
        EXPECT_EQ(drawList.batches[0].seenBySun.count, 2);
        ASSERT_EQ(drawList.instances.size(), 4);
        EXPECT_FLOAT_EQ(GetX(drawList, 0), 2.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, 1), 4.0f);
    }

    TEST(DrawListTests, WhatNobodySeesIsLeftOut)
    {
        // The sun stands to the right, so only what is high and to the right throws its shadow into the picture.
        const auto lift = [](float x) { return glm::translate(glm::mat4(1.0f), glm::vec3(x, 15.0f, 0.0f)); };

        // Seen by the sun, by nobody, by both, by the camera because it throws no shadow, by the sun again, and by nobody
        // because the shadows fall beside the picture.
        const Scene scene{.objects = {SceneObject{.model = {1}, .transform = lift(20.0f)},
                                      SceneObject{.model = {1}, .transform = Move(50.0f)},
                                      SceneObject{.model = {1}, .transform = Move(5.0f)},
                                      SceneObject{.model = {1}, .transform = Move(6.0f), .isThrowingShadow = false},
                                      SceneObject{.model = {1}, .transform = lift(22.0f)},
                                      SceneObject{.model = {1}, .transform = lift(-20.0f)},
                                      SceneObject{.model = {1}, .transform = Move(20.0f)}}};
        const DrawListViews views{
            .camera = ShowUpTo(10.0f), .sun = ShowUpTo(30.0f), .directionToSun = glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f))};
        DrawList drawList;
        BuildDrawList(scene, Models, views, drawList);

        ASSERT_EQ(drawList.batches.size(), 1);
        ASSERT_EQ(drawList.instances.size(), 4);
        const DrawBatch& batch = drawList.batches[0];
        ASSERT_EQ(batch.seenBySun.count, 3);
        EXPECT_FLOAT_EQ(GetX(drawList, batch.seenBySun.first), 20.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, batch.seenBySun.first + 1), 22.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, batch.seenBySun.first + 2), 5.0f);
        ASSERT_EQ(batch.seenByCamera.count, 2);
        EXPECT_FLOAT_EQ(GetX(drawList, batch.seenByCamera.first), 5.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, batch.seenByCamera.first + 1), 6.0f);
    }

    TEST(DrawListTests, WithoutShadowsTheSunSeesNothing)
    {
        const Scene scene{.objects = {SceneObject{.model = {1}}, SceneObject{.model = {1}, .transform = Move(50.0f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, DrawListViews{.camera = ShowUpTo(10.0f)}, drawList);

        ASSERT_EQ(drawList.batches.size(), 1);
        EXPECT_EQ(drawList.batches[0].seenByCamera.count, 1);
        EXPECT_EQ(drawList.batches[0].seenBySun.count, 0);
    }

    TEST(DrawListTests, PlacesOfUnseenThingsAreRemembered)
    {
        Scene scene{.objects = {SceneObject{.model = {1}, .id = 1, .transform = Move(11.0f)}}};
        const DrawListViews views{.camera = ShowUpTo(10.0f)};
        DrawList drawList;
        BuildDrawList(scene, Models, views, drawList);
        EXPECT_TRUE(drawList.instances.empty());

        scene.objects[0].transform = Move(9.0f);
        BuildDrawList(scene, Models, views, drawList);
        ASSERT_EQ(drawList.instances.size(), 1);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0, 10.0f), 11.0f);
    }

    TEST(DrawListTests, PreviousPlacesAreRemembered)
    {
        Scene scene{.objects = {SceneObject{.model = {1}, .id = 5, .transform = Move(1.0f)},
                                SceneObject{.model = {1}, .id = 6, .transform = Move(2.0f)}}};
        DrawList drawList;
        BuildDrawList(scene, Models, SeeAll, drawList);

        // Nothing is known about the time before the first frame, so nothing moves.
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), 1.0f);

        // The first object is gone, the second one has moved, and there is a new one.
        scene.objects = {SceneObject{.model = {1}, .id = 7, .transform = Move(9.0f)},
                         SceneObject{.model = {1}, .id = 6, .transform = Move(3.0f)}};
        BuildDrawList(scene, Models, SeeAll, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), 9.0f);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 2.0f);

        // Only the last frame counts.
        BuildDrawList(scene, Models, SeeAll, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 3.0f);
    }

    TEST(DrawListTests, PartsOfAnObjectMoveByThemselves)
    {
        Scene scene{
            .objects = {SceneObject{.model = {1}, .id = 1}, SceneObject{.model = {0}, .id = 2, .firstNodeTransform = 0}},
            .nodeTransforms = {Move(20.0f), Move(3.0f), Move(4.0f)}};
        DrawList drawList;
        BuildDrawList(scene, Models, SeeAll, drawList);
        scene.nodeTransforms[2] = Move(5.0f);
        BuildDrawList(scene, Models, SeeAll, drawList);

        // The hull, two wheels, then the block.
        ASSERT_EQ(drawList.instances.size(), 4);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 23.0f);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 2), 24.0f);
        EXPECT_FLOAT_EQ(GetX(drawList, 2), 25.0f);
    }

    TEST(DrawListTests, MovementOfTheCameraIsSeenOnThingsThatStandStill)
    {
        const Scene scene{.objects = {SceneObject{.model = {1}, .transform = Move(1.0f)}}};
        const DrawListViews movedViews{.camera = SeeAll.camera * Move(-4.0f)};
        DrawList drawList;

        // There is no picture before the first one.
        BuildDrawList(scene, Models, movedViews, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), -3.0f);

        BuildDrawList(scene, Models, SeeAll, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), -3.0f);

        BuildDrawList(scene, Models, SeeAll, drawList);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), 1.0f);
    }

    TEST(DrawListTests, EmptySceneDrawsNothing)
    {
        DrawList drawList{.instances = std::vector<InstanceData>(5), .batches = std::vector<DrawBatch>(5)};
        BuildDrawList(Scene{}, Models, SeeAll, drawList);

        EXPECT_TRUE(drawList.instances.empty());
        EXPECT_TRUE(drawList.batches.empty());
    }

    TEST(DrawListTests, TransparentNodesAreKeptApartButThrowTheirShadow)
    {
        const Scene scene{
            .objects = {SceneObject{.model = {0}, .opacity = 0.5f, .firstTransparentNode = 1}, SceneObject{.model = {0}}}};
        DrawList drawList;
        BuildDrawList(scene, Models, SeeAll, drawList);

        // The hulls stay as they are.
        ASSERT_EQ(drawList.batches.size(), 2);
        EXPECT_EQ(drawList.batches[0].seenByCamera.count, 2);
        EXPECT_EQ(drawList.batches[0].transparent.count, 0);

        const DrawBatch& wheels = drawList.batches[1];
        EXPECT_EQ(wheels.seenByCamera.count, 2);
        EXPECT_EQ(wheels.seenBySun.count, 4);
        ASSERT_EQ(wheels.transparent.count, 2);
        for (std::uint32_t index = 0; index < 2; ++index)
        {
            EXPECT_FLOAT_EQ(drawList.instances.at(wheels.transparent.first + index).opacity, 0.5f);
            EXPECT_FLOAT_EQ(drawList.instances.at(wheels.seenByCamera.first + index).opacity, 1.0f);
        }
    }

    TEST(DrawListTests, PlantIsSeenWhenOnlyTheWindBringsItIntoThePicture)
    {
        const glm::mat4 place = glm::translate(glm::mat4(1.0f), glm::vec3(11.0f, 5.0f, 0.0f));
        DrawList drawList;
        const DrawListViews views{.camera = ShowUpTo(10.0f)};

        BuildDrawList(Scene{.objects = {SceneObject{.model = {1}, .transform = place}}}, Models, views, drawList);
        EXPECT_TRUE(drawList.batches.empty());

        BuildDrawList(Scene{.objects = {SceneObject{.model = {1}, .transform = place, .windBend = 0.1f}}}, Models, views,
                      drawList);
        EXPECT_EQ(drawList.batches.size(), 1);
    }

    TEST(DrawListTests, OnlyTheCrownHasMovingLeaves)
    {
        // The hull is the trunk, the wheels are the crown.
        const Scene scene{.objects = {SceneObject{.model = {0}, .windBend = 0.01f, .leafShift = 0.1f, .firstLeafNode = 1}}};
        DrawList drawList;
        BuildDrawList(scene, Models, SeeAll, drawList);

        ASSERT_EQ(drawList.instances.size(), 3);
        EXPECT_FLOAT_EQ(drawList.instances[0].leafShift, 0.0f);
        EXPECT_FLOAT_EQ(drawList.instances[1].leafShift, 0.1f);
        EXPECT_FLOAT_EQ(drawList.instances[2].leafShift, 0.1f);
        EXPECT_FLOAT_EQ(drawList.instances[0].windBend, 0.01f);
    }

    TEST(DrawListTests, ObjectsAreFoundAgainInAnotherOrder)
    {
        const auto createObject = [](std::uint32_t id, float x)
        { return SceneObject{.model = {1}, .id = id, .transform = Move(x)}; };
        DrawList drawList;
        BuildDrawList(Scene{.objects = {createObject(1, 10.0f), createObject(2, 20.0f), createObject(3, 30.0f)}}, Models,
                      SeeAll, drawList);

        // The first one is gone, the others have changed places, and a new one has come between them.
        BuildDrawList(Scene{.objects = {createObject(3, 31.0f), createObject(4, 41.0f), createObject(2, 21.0f)}}, Models,
                      SeeAll, drawList);

        ASSERT_EQ(drawList.instances.size(), 3u);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 0), 30.0f);
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 1), 41.0f); // Was nowhere before, so it stands still
        EXPECT_FLOAT_EQ(GetPreviousX(drawList, 2), 20.0f);
    }
}
