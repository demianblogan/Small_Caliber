#include "Renderer/Camera.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr float Tolerance = 1e-4f;

        // What the video card does after the vertex shader. The middle of the picture is (0, 0), its upper right corner
        // (1, 1); z is the depth.
        glm::vec3 Project(const Camera& camera, float aspectRatio, const glm::vec3& point)
        {
            const glm::vec4 clip = CalculateViewProjection(camera, aspectRatio) * glm::vec4(point, 1.0f);

            return glm::vec3(clip) / clip.w;
        }
    }

    TEST(CameraTests, TargetIsInTheMiddleOfThePicture)
    {
        const Camera camera{.target = glm::vec3(2.0f, 0.0f, -1.0f)};

        const glm::vec3 projected = Project(camera, 1.5f, camera.target);

        EXPECT_NEAR(projected.x, 0.0f, Tolerance);
        EXPECT_NEAR(projected.y, 0.0f, Tolerance);
    }

    TEST(CameraTests, AxesOfTheWorldPointWhereExpected)
    {
        // +X is to the right, and -Z, away from the camera, is higher in the picture.
        EXPECT_GT(Project(Camera{}, 1.0f, glm::vec3(1.0f, 0.0f, 0.0f)).x, 0.0f);
        EXPECT_GT(Project(Camera{}, 1.0f, glm::vec3(0.0f, 0.0f, -1.0f)).y, 0.0f);
    }

    TEST(CameraTests, DepthIsReversed)
    {
        const Camera camera;
        const glm::vec3 forward = glm::normalize(camera.target - camera.position);

        EXPECT_NEAR(Project(camera, 1.0f, camera.position + forward * camera.nearDistance).z, 1.0f, Tolerance);
        EXPECT_NEAR(Project(camera, 1.0f, camera.position + forward * camera.farDistance).z, 0.0f, Tolerance);
    }

    TEST(CameraTests, DepthTurnsBackIntoMeters)
    {
        const Camera camera;
        const CameraAxes axes = CalculateAxes(camera);
        const glm::vec2 factors = CalculateDepthFactors(camera);

        for (const float distance : {0.1f, 1.0f, 15.0f, 41.0f, 100.0f})
        {
            const glm::vec3 point = camera.position + axes.forward * distance + axes.right * 0.3f;
            const glm::vec4 projected = CalculateViewProjection(camera, 1.5f) * glm::vec4(point, 1.0f);
            const float depth = projected.z / projected.w;

            EXPECT_NEAR(factors.x / (depth + factors.y), distance, distance * 0.001f);
        }
    }

    TEST(CameraTests, ShapesKeepTheirProportionsInAnyWindow)
    {
        const glm::vec3 point(1.0f, 0.0f, -1.0f);

        const glm::vec3 square = Project(Camera{}, 1.0f, point);
        const glm::vec3 wide = Project(Camera{}, 2.0f, point);

        // In a window twice as wide, the same number of pixels is half as large a part of it.
        EXPECT_NEAR(wide.x, square.x / 2.0f, Tolerance);
        EXPECT_NEAR(wide.y, square.y, Tolerance);
    }

    TEST(CameraTests, PointAtAHeightIsSeenAtItsPlace)
    {
        const Camera camera{.position = glm::vec3(3.0f, 40.0f, 20.0f), .target = glm::vec3(3.0f, 0.0f, 0.0f)};
        constexpr float WideAspectRatio = 16.0f / 9.0f;
        constexpr float Height = 1.5f;

        for (const glm::vec2& place : {glm::vec2(0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(-0.7f, -0.4f)})
        {
            const glm::vec3 point = FindPointAtHeight(camera, WideAspectRatio, place, Height);
            const glm::vec4 projected = CalculateViewProjection(camera, WideAspectRatio) * glm::vec4(point, 1.0f);

            EXPECT_NEAR(point.y, Height, 1e-3f);
            EXPECT_NEAR(projected.x / projected.w, place.x, 1e-3f);
            EXPECT_NEAR(projected.y / projected.w, place.y, 1e-3f);
        }
    }
}
