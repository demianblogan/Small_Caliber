#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

namespace SmallCaliber::World
{
    TEST(SceneObjectsTests, OnlyThingsWithAnAppearanceAreListed)
    {
        entt::registry registry;
        registry.emplace<Placement>(registry.create());

        const entt::entity visible = registry.create();
        registry.emplace<Placement>(visible);
        registry.emplace<Appearance>(visible, Appearance{.model = {.index = 7}, .paintColor = glm::vec3(0.5f)});

        Renderer::Scene scene;
        scene.objects.resize(3); // The old content must go
        CollectSceneObjects(registry, 1.0f, scene);

        ASSERT_EQ(scene.objects.size(), 1);
        EXPECT_EQ(scene.objects[0].model.index, 7);
        EXPECT_EQ(scene.objects[0].id, entt::to_integral(visible));
        EXPECT_EQ(scene.objects[0].paintColor, glm::vec3(0.5f));
    }

    TEST(SceneObjectsTests, ThingIsScaledThenTurnedThenMoved)
    {
        entt::registry registry;
        const entt::entity thing = registry.create();
        registry.emplace<Appearance>(thing);
        registry.emplace<Placement>(thing, Placement{.position = glm::vec3(10.0f, 0.0f, 20.0f),
                                                     .heading = glm::radians(90.0f),
                                                     .scale = glm::vec3(1.0f, 1.0f, 3.0f)});

        Renderer::Scene scene;
        CollectSceneObjects(registry, 1.0f, scene);
        ASSERT_EQ(scene.objects.size(), 1);

        // The front, at first 1 m to -Z, is 3 m away after the scaling. A quarter turn to the left brings it to -X.
        const glm::vec3 front(scene.objects[0].transform * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f));
        EXPECT_NEAR(glm::distance(front, glm::vec3(7.0f, 0.0f, 20.0f)), 0.0f, 1e-4f);
    }

    TEST(SceneObjectsTests, MovingThingIsDrawnBetweenItsLastTwoPlaces)
    {
        entt::registry registry;
        const entt::entity thing = registry.create();
        registry.emplace<Appearance>(thing);
        registry.emplace<PreviousPlacement>(thing);
        Placement& placement = registry.emplace<Placement>(
            thing, Placement{.position = glm::vec3(2.0f, 0.0f, 0.0f), .heading = glm::radians(170.0f)});
        RememberPlacements(registry);
        placement.position.x = 4.0f;
        placement.heading = glm::radians(-170.0f);

        Renderer::Scene scene;
        CollectSceneObjects(registry, 0.5f, scene);
        ASSERT_EQ(scene.objects.size(), 1);

        // The short way from 170 to -170 degrees goes through 180: the front points to +Z.
        const glm::vec3 front(scene.objects[0].transform * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f));
        EXPECT_NEAR(glm::distance(front, glm::vec3(3.0f, 0.0f, 1.0f)), 0.0f, 1e-4f);
    }

    TEST(SceneObjectsTests, PosesAreKeptApart)
    {
        entt::registry registry;
        for (const std::size_t nodeCount : {std::size_t{2}, std::size_t{0}, std::size_t{3}})
        {
            const entt::entity thing = registry.create();
            registry.emplace<Placement>(thing);
            registry.emplace<Appearance>(thing);
            if (nodeCount > 0)
                registry.emplace<Pose>(thing, std::vector(nodeCount, glm::mat4(static_cast<float>(nodeCount))));
        }

        Renderer::Scene scene;
        CollectSceneObjects(registry, 1.0f, scene);

        ASSERT_EQ(scene.nodeTransforms.size(), 5);
        for (const Renderer::SceneObject& object : scene.objects)
            if (object.firstNodeTransform.has_value())
            {
                const float nodeCount = scene.nodeTransforms[*object.firstNodeTransform][0][0];
                EXPECT_EQ(scene.nodeTransforms.at(*object.firstNodeTransform + static_cast<std::size_t>(nodeCount) - 1),
                          glm::mat4(nodeCount));
            }
        EXPECT_EQ(std::ranges::count(scene.objects, std::nullopt, &Renderer::SceneObject::firstNodeTransform), 1);
    }

    TEST(SceneObjectsTests, TransparencyAndWindArePassedOn)
    {
        entt::registry registry;
        const entt::entity thing = registry.create();
        registry.emplace<Placement>(thing);
        registry.emplace<Appearance>(thing,
                                     Appearance{.windBend = 0.2f, .leafShift = 0.1f, .firstLeafNode = 1, .windShare = 0.5f});
        registry.emplace<Transparency>(thing, Transparency{.opacity = 0.3f, .firstNode = 1});

        Renderer::Scene scene;
        CollectSceneObjects(registry, 1.0f, scene);

        ASSERT_EQ(scene.objects.size(), 1);
        EXPECT_FLOAT_EQ(scene.objects[0].opacity, 0.3f);
        EXPECT_EQ(scene.objects[0].firstTransparentNode, 1);
        EXPECT_FLOAT_EQ(scene.objects[0].windBend, 0.2f);
        EXPECT_FLOAT_EQ(scene.objects[0].leafShift, 0.1f);
        EXPECT_EQ(scene.objects[0].firstLeafNode, 1);
        EXPECT_FLOAT_EQ(scene.objects[0].windShare, 0.5f);
    }

    TEST(SceneObjectsTests, LeaningThingIsDrawnBetweenItsLastTwoStances)
    {
        entt::registry registry;
        const entt::entity thing = registry.create();
        registry.emplace<Appearance>(thing);
        registry.emplace<Placement>(thing);
        registry.emplace<Stance>(thing, Stance{.lean = {.height = -0.4f, .pitch = 0.2f}});

        Renderer::Scene scene;
        CollectSceneObjects(registry, 0.5f, scene);
        ASSERT_EQ(scene.objects.size(), 1);

        // The front, which is -Z, is up.
        const glm::vec3 middle(scene.objects[0].transform[3]);
        const glm::vec3 front(scene.objects[0].transform * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f));
        EXPECT_NEAR(middle.y, -0.2f, 1e-5f);
        EXPECT_NEAR(front.y - middle.y, std::sin(0.1f), 1e-5f);
    }
}
