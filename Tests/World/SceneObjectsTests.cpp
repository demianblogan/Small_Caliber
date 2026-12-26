#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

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

        std::vector<Renderer::SceneObject> objects(3); // The old content must go
        CollectSceneObjects(registry, 1.0f, objects);

        ASSERT_EQ(objects.size(), 1);
        EXPECT_EQ(objects[0].model.index, 7);
        EXPECT_EQ(objects[0].paintColor, glm::vec3(0.5f));
    }

    TEST(SceneObjectsTests, ThingIsScaledThenTurnedThenMoved)
    {
        entt::registry registry;
        const entt::entity thing = registry.create();
        registry.emplace<Appearance>(thing);
        registry.emplace<Placement>(thing, Placement{.position = glm::vec3(10.0f, 0.0f, 20.0f),
                                                     .heading = glm::radians(90.0f),
                                                     .scale = glm::vec3(1.0f, 1.0f, 3.0f)});

        std::vector<Renderer::SceneObject> objects;
        CollectSceneObjects(registry, 1.0f, objects);
        ASSERT_EQ(objects.size(), 1);

        // The front, at first 1 m to -Z, is 3 m away after the scaling. A quarter turn to the left brings it to -X.
        const glm::vec3 front(objects[0].transform * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f));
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

        std::vector<Renderer::SceneObject> objects;
        CollectSceneObjects(registry, 0.5f, objects);
        ASSERT_EQ(objects.size(), 1);

        // The short way from 170 to -170 degrees goes through 180: the front points to +Z.
        const glm::vec3 front(objects[0].transform * glm::vec4(0.0f, 0.0f, -1.0f, 1.0f));
        EXPECT_NEAR(glm::distance(front, glm::vec3(3.0f, 0.0f, 1.0f)), 0.0f, 1e-4f);
    }
}
