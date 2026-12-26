#include "Renderer/SceneLight.h"
#include "Renderer/SunView.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <array>
#include <cmath>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr int MapSize = 2048;
        constexpr float AspectRatio = 16.0f / 9.0f;

        // As in the game: 46 m of the ground are seen in the middle row.
        const Camera GameCamera{.position = glm::vec3(0.0f, 35.5f, 20.5f)};

        // High, straight above, low from the side, low from the front and as low as possible from behind.
        const std::array DirectionsToSun{
            glm::normalize(glm::vec3(0.45f, 0.95f, 0.35f)),
            glm::vec3(0.0f, 1.0f, 0.0f),
            glm::normalize(glm::vec3(1.0f, 0.3f, 0.0f)),
            glm::normalize(glm::vec3(0.0f, 0.3f, -1.0f)),
            CalculateDirectionToSun({.heightInDegrees = SunLight::MinHeightInDegrees, .headingInDegrees = 180.0f}),
        };

        // The middle of the shadow map is (0, 0), its upper right corner (1, 1); z is the depth.
        glm::vec3 Project(const SunView& view, const glm::vec3& point)
        {
            return glm::vec3(view.viewProjection * glm::vec4(point, 1.0f));
        }

        void ExpectInside(const SunView& view, const glm::vec3& point)
        {
            const glm::vec3 projected = Project(view, point);

            EXPECT_LT(std::abs(projected.x), 1.0f);
            EXPECT_LT(std::abs(projected.y), 1.0f);
            EXPECT_GT(projected.z, 0.0f);
            EXPECT_LT(projected.z, 1.0f);
        }
    }

    TEST(SunViewTests, ShowsEverythingThatTheCameraShows)
    {
        for (const glm::vec3& directionToSun : DirectionsToSun)
            for (const float aspectRatio : {4.0f / 3.0f, AspectRatio, 21.0f / 9.0f})
            {
                const SunView view = CalculateSunView(GameCamera, aspectRatio, directionToSun, MapSize);
                for (const float height : {0.0f, 5.0f, 10.0f})
                    for (const float x : {-1.0f, 0.0f, 1.0f})
                        for (const float y : {-1.0f, 0.0f, 1.0f})
                            ExpectInside(view, FindPointAtHeight(GameCamera, aspectRatio, glm::vec2(x, y), height));
            }
    }

    TEST(SunViewTests, ShowsHighThingsBesideThePictureThatThrowShadowsIntoIt)
    {
        for (const glm::vec3& directionToSun : DirectionsToSun)
        {
            const SunView view = CalculateSunView(GameCamera, AspectRatio, directionToSun, MapSize);
            for (const float x : {-1.0f, 1.0f})
                for (const float y : {-1.0f, 1.0f})
                {
                    const glm::vec3 ground = FindPointAtHeight(GameCamera, AspectRatio, glm::vec2(x, y), 0.0f);
                    ExpectInside(view, ground + directionToSun * (10.0f / directionToSun.y));
                }
        }
    }

    TEST(SunViewTests, ThingAndItsShadowAreAtTheSamePlaceAndTheThingIsNearer)
    {
        const glm::vec3& directionToSun = DirectionsToSun.front();
        const SunView view = CalculateSunView(GameCamera, AspectRatio, directionToSun, MapSize);
        const glm::vec3 shadow(3.0f, 0.0f, -2.0f);

        const glm::vec3 projectedShadow = Project(view, shadow);
        const glm::vec3 projectedThing = Project(view, shadow + directionToSun * 2.0f);

        constexpr float Tolerance = 1e-4f;
        EXPECT_NEAR(projectedThing.x, projectedShadow.x, Tolerance);
        EXPECT_NEAR(projectedThing.y, projectedShadow.y, Tolerance);
        EXPECT_GT(projectedThing.z, projectedShadow.z);
    }

    TEST(SunViewTests, SizesAreInMeters)
    {
        const glm::vec3& directionToSun = DirectionsToSun.front();
        const SunView view = CalculateSunView(GameCamera, AspectRatio, directionToSun, MapSize);
        const glm::vec3 place = Project(view, glm::vec3(0.0f));

        // Two meters to the sun, then two meters to the side.
        const glm::vec3 nearer = Project(view, directionToSun * 2.0f);
        const glm::vec3 side = glm::normalize(glm::cross(directionToSun, glm::vec3(0.0f, 1.0f, 0.0f)));
        const glm::vec3 beside = Project(view, side * 2.0f);

        constexpr float Tolerance = 1e-3f;
        EXPECT_NEAR((nearer.z - place.z) * view.depthRange, 2.0f, Tolerance);
        EXPECT_NEAR(glm::length(glm::vec2(beside - place)) * view.width * 0.5f, 2.0f, Tolerance);
        EXPECT_FLOAT_EQ(view.texelSize * static_cast<float>(MapSize), view.width);
    }

    TEST(SunViewTests, MovesByWholePixels)
    {
        const glm::vec3& directionToSun = DirectionsToSun.front();
        const SunView firstView = CalculateSunView(GameCamera, AspectRatio, directionToSun, MapSize);
        const glm::vec3 firstPlace = Project(firstView, glm::vec3(0.0f));

        for (const glm::vec3& movement :
             {glm::vec3(0.013f, 0.0f, 0.0f), glm::vec3(1.234f, 0.0f, -0.777f), glm::vec3(-20.05f, 0.0f, 11.11f)})
        {
            Camera camera = GameCamera;
            camera.position += movement;
            camera.target += movement;
            const SunView view = CalculateSunView(camera, AspectRatio, directionToSun, MapSize);

            EXPECT_EQ(view.texelSize, firstView.texelSize);
            const glm::vec3 place = Project(view, glm::vec3(0.0f));
            const glm::vec2 pixels = glm::vec2(place - firstPlace) * (static_cast<float>(MapSize) * 0.5f);
            constexpr float Tolerance = 0.01f;
            EXPECT_NEAR(pixels.x, std::round(pixels.x), Tolerance);
            EXPECT_NEAR(pixels.y, std::round(pixels.y), Tolerance);
        }
    }

    TEST(SunViewTests, PixelsAreSmall)
    {
        // About as large as the pixels of the picture, or the shadows would look coarse.
        const SunView view = CalculateSunView(GameCamera, AspectRatio, DirectionsToSun.front(), MapSize);

        EXPECT_LT(view.texelSize, 0.035f);
    }
}
