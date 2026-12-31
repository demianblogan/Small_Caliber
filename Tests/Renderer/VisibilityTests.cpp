#include "Renderer/Camera.h"
#include "Renderer/Visibility.h"

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <array>

namespace SmallCaliber::Renderer
{
    TEST(VisibilityTests, SphereHoldsAllPoints)
    {
        const std::array vertices{Vertex{.position = {1.0f, 0.0f, 0.0f}}, Vertex{.position = {5.0f, 0.0f, 0.0f}},
                                  Vertex{.position = {3.0f, 1.0f, 0.0f}}};
        const BoundingSphere sphere = CalculateBoundingSphere(vertices);

        EXPECT_FLOAT_EQ(sphere.middle.x, 3.0f);
        for (const Vertex& vertex : vertices)
            EXPECT_LE(glm::distance(sphere.middle, vertex.position), sphere.radius);
        EXPECT_LT(sphere.radius, 2.1f);
    }

    TEST(VisibilityTests, NothingHasNoSize)
    {
        EXPECT_FLOAT_EQ(CalculateBoundingSphere({}).radius, 0.0f);
    }

    TEST(VisibilityTests, SphereGrowsWithTheLongestSide)
    {
        glm::mat4 transform = glm::translate(glm::mat4(1.0f), glm::vec3(10.0f, 0.0f, 0.0f));
        transform = glm::rotate(transform, 0.7f, glm::vec3(0.0f, 1.0f, 0.0f));
        transform = glm::scale(transform, glm::vec3(1.0f, 3.0f, 2.0f));
        const BoundingSphere sphere = TransformSphere(BoundingSphere{.radius = 2.0f}, transform);

        EXPECT_NEAR(sphere.middle.x, 10.0f, 0.001f);
        EXPECT_NEAR(sphere.radius, 6.0f, 0.001f);
    }

    TEST(VisibilityTests, OnlyWhatReachesIntoThePictureIsSeen)
    {
        const VisibleSpace space(glm::scale(glm::mat4(1.0f), glm::vec3(0.1f)));

        EXPECT_TRUE(space.Contains(BoundingSphere{}));
        EXPECT_TRUE(space.Contains(BoundingSphere{.middle = {11.0f, 0.0f, 0.0f}, .radius = 1.5f}));
        EXPECT_FALSE(space.Contains(BoundingSphere{.middle = {11.0f, 0.0f, 0.0f}, .radius = 0.5f}));
        EXPECT_FALSE(space.Contains(BoundingSphere{.middle = {0.0f, -12.0f, 0.0f}, .radius = 1.0f}));

        // A ball around the whole picture.
        EXPECT_TRUE(space.Contains(BoundingSphere{.middle = {100.0f, 0.0f, 0.0f}, .radius = 200.0f}));
    }

    TEST(VisibilityTests, ShadowReachesIntoThePictureFromBesideIt)
    {
        // The picture is 20 m wide, and the sun stands to the right.
        const VisibleSpace space(glm::scale(glm::mat4(1.0f), glm::vec3(0.1f)));
        const glm::vec3 directionToSun = glm::normalize(glm::vec3(1.0f, 1.0f, 0.0f));

        const BoundingSphere right{.middle = {15.0f, 6.0f, 0.0f}, .radius = 1.0f};
        EXPECT_FALSE(space.Contains(right));
        EXPECT_TRUE(space.ContainsShadow(right, directionToSun));

        // From the other side the shadow falls away from the picture, and a low thing has a short one.
        const BoundingSphere left{.middle = {-15.0f, 6.0f, 0.0f}, .radius = 1.0f};
        EXPECT_FALSE(space.ContainsShadow(left, directionToSun));
        const BoundingSphere low{.middle = {15.0f, 1.0f, 0.0f}, .radius = 1.0f};
        EXPECT_FALSE(space.ContainsShadow(low, directionToSun));

        EXPECT_TRUE(space.ContainsShadow(BoundingSphere{}, directionToSun));
    }

    TEST(VisibilityTests, CornersOfTheCameraAreSeen)
    {
        const Camera camera{.position = {0.0f, 30.0f, 15.0f}, .target = {0.0f, 0.0f, 0.0f}};
        constexpr float AspectRatio = 16.0f / 9.0f;
        const VisibleSpace space(CalculateViewProjection(camera, AspectRatio));

        for (const float x : {-1.0f, 1.0f})
            for (const float y : {-1.0f, 1.0f})
            {
                const glm::vec3 inside = FindPointAtHeight(camera, AspectRatio, glm::vec2(x, y) * 0.99f, 0.0f);
                const glm::vec3 outside = FindPointAtHeight(camera, AspectRatio, glm::vec2(x, y) * 1.1f, 0.0f);
                EXPECT_TRUE(space.Contains(BoundingSphere{.middle = inside}));
                EXPECT_FALSE(space.Contains(BoundingSphere{.middle = outside}));
            }
    }
}
