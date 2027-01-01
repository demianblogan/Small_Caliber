#include "World/LevelCamera.h"

#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace SmallCaliber::World
{
    namespace
    {
        constexpr float Tolerance = 0.01f;
        constexpr float Wide = 16.0f / 9.0f;
        constexpr float TickSeconds = 1.0f / 60.0f;
        constexpr LevelSize LargeLevel{.width = 116.0f, .depth = 60.0f};

        // The point of the ground that is seen at a place of the picture: (0, 0) is its middle, (1, 1) the upper right corner.
        glm::vec3 FindGroundPoint(const LevelCamera& levelCamera, float aspectRatio, const glm::vec2& place)
        {
            const Renderer::Camera camera = levelCamera.GetCamera(aspectRatio, 1.0f);
            const glm::mat4 toWorld = glm::inverse(Renderer::CalculateViewProjection(camera, aspectRatio));
            const glm::vec4 point = toWorld * glm::vec4(place, 0.5f, 1.0f);
            const glm::vec3 direction = glm::vec3(point) / point.w - camera.position;

            return camera.position - direction * (camera.position.y / direction.y);
        }

        // Where a point of the world is in the picture: from -1 to 1.
        glm::vec2 FindPlaceInPicture(const Renderer::Camera& camera, float aspectRatio, const glm::vec3& point)
        {
            const glm::vec4 place = Renderer::CalculateViewProjection(camera, aspectRatio) * glm::vec4(point, 1.0f);

            return glm::vec2(place) / place.w;
        }

        LevelCamera CreateCameraAt(const glm::vec3& point, float aspectRatio, LevelSize levelSize = LargeLevel)
        {
            LevelCamera camera(ViewSettings{}, levelSize);
            camera.Reset(point, aspectRatio);

            return camera;
        }
    }

    TEST(LevelCameraTests, MiddleOfThePictureHasTheAskedWidth)
    {
        const LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide);

        EXPECT_NEAR(FindGroundPoint(camera, Wide, {-1.0f, 0.0f}).x, -23.0f, Tolerance);
        EXPECT_NEAR(FindGroundPoint(camera, Wide, {1.0f, 0.0f}).x, 23.0f, Tolerance);
    }

    TEST(LevelCameraTests, EveryPictureShowsAtLeastAsMuchAsAWideOne)
    {
        const LevelCamera wideCamera = CreateCameraAt(glm::vec3(0.0f), Wide);
        const float top = FindGroundPoint(wideCamera, Wide, {0.0f, 1.0f}).z;
        const float bottom = FindGroundPoint(wideCamera, Wide, {0.0f, -1.0f}).z;

        for (const float aspectRatio : {1.0f, 4.0f / 3.0f, 21.0f / 9.0f, 32.0f / 9.0f})
        {
            const LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), aspectRatio);

            EXPECT_GE(FindGroundPoint(camera, aspectRatio, {1.0f, 0.0f}).x, 23.0f - Tolerance) << aspectRatio;
            EXPECT_LE(FindGroundPoint(camera, aspectRatio, {0.0f, 1.0f}).z, top + Tolerance) << aspectRatio;
            EXPECT_GE(FindGroundPoint(camera, aspectRatio, {0.0f, -1.0f}).z, bottom - Tolerance) << aspectRatio;
        }
    }

    TEST(LevelCameraTests, StopsAtTheEdgesOfTheLevel)
    {
        const float border = ViewSettings{}.visibleBorder;
        const LevelCamera upperLeft = CreateCameraAt(glm::vec3(-58.0f, 0.0f, -30.0f), Wide);
        const LevelCamera lowerRight = CreateCameraAt(glm::vec3(58.0f, 0.0f, 30.0f), Wide);

        EXPECT_NEAR(FindGroundPoint(upperLeft, Wide, {-1.0f, 0.0f}).x, -58.0f - border, Tolerance);
        EXPECT_NEAR(FindGroundPoint(upperLeft, Wide, {0.0f, 1.0f}).z, -30.0f - border, Tolerance);
        EXPECT_NEAR(FindGroundPoint(lowerRight, Wide, {1.0f, 0.0f}).x, 58.0f + border, Tolerance);
        EXPECT_NEAR(FindGroundPoint(lowerRight, Wide, {0.0f, -1.0f}).z, 30.0f + border, Tolerance);
    }

    TEST(LevelCameraTests, StandsStillWhenTheLevelFitsIntoThePicture)
    {
        constexpr LevelSize SmallLevel{.width = 30.0f, .depth = 16.0f};
        LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide, SmallLevel);
        const glm::vec3 start = camera.GetCamera(Wide, 1.0f).position;

        for (int tick = 0; tick < 60; ++tick)
            camera.Update(glm::vec3(15.0f, 0.0f, -8.0f), Wide, TickSeconds);

        EXPECT_EQ(camera.GetCamera(Wide, 1.0f).position, start);

        // The level is in the middle: the same amount of landscape is seen above it and below it.
        EXPECT_NEAR(FindGroundPoint(camera, Wide, {0.0f, 1.0f}).z, -FindGroundPoint(camera, Wide, {0.0f, -1.0f}).z, Tolerance);
    }

    TEST(LevelCameraTests, FollowsSoftlyAndArrives)
    {
        const glm::vec3 goal(10.0f, 0.0f, 5.0f);
        LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide);

        camera.Update(goal, Wide, TickSeconds);
        const float firstStep = camera.GetCamera(Wide, 1.0f).target.x;
        EXPECT_GT(firstStep, 0.0f);
        EXPECT_LT(firstStep, 2.0f);

        // Between two ticks the picture is between their two places.
        EXPECT_NEAR(camera.GetCamera(Wide, 0.5f).target.x, firstStep * 0.5f, Tolerance);

        for (int tick = 0; tick < 120; ++tick)
            camera.Update(goal, Wide, TickSeconds);

        EXPECT_NEAR(glm::distance(camera.GetCamera(Wide, 1.0f).target, goal), 0.0f, Tolerance);
    }

    TEST(LevelCameraTests, KickIsShortAndDoesNotMoveTheAim)
    {
        for (const float zoom : {0.0f, 5.0f})
        {
            LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide);
            camera.Zoom(zoom);
            camera.Reset(glm::vec3(0.0f), Wide);
            camera.Kick(glm::vec3(1.0f, 0.0f, 0.0f));

            // The middle of the level moves to the other side, as far on the screen with every zoom.
            float farthest = 0.0f;
            for (int tick = 0; tick < 30; ++tick)
            {
                camera.Update(glm::vec3(0.0f), Wide, TickSeconds);
                farthest = std::min(farthest, FindPlaceInPicture(camera.GetCamera(Wide, 1.0f), Wide, glm::vec3(0.0f)).x);
                EXPECT_NEAR(camera.GetSteadyCamera(Wide, 1.0f).target.x, 0.0f, 1e-5f);
            }
            EXPECT_LT(farthest, -0.008f);
            EXPECT_GT(farthest, -0.018f);

            // It is over after half a second.
            EXPECT_LT(std::abs(FindPlaceInPicture(camera.GetCamera(Wide, 1.0f), Wide, glm::vec3(0.0f)).x), 0.001f);
        }
    }

    TEST(LevelCameraTests, AfterABlowItDriftsSoftlyPastThePointAndComesBack)
    {
        constexpr float Speed = 8.0f; // In meters per second

        // Returns how far the camera looks past the place where the car has stopped.
        const auto hit = [](float lostSpeed)
        {
            LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide);
            glm::vec3 car(0.0f);
            for (int tick = 0; tick < 60; ++tick)
            {
                car.x += Speed * TickSeconds;
                camera.Update(car, Wide, TickSeconds);
            }

            camera.Push(glm::vec3(lostSpeed, 0.0f, 0.0f));
            float farthest = -Speed;
            float previousPlace = camera.GetCamera(Wide, 1.0f).target.x;
            float previousSpeed = Speed;
            for (int tick = 0; tick < 120; ++tick)
            {
                camera.Update(car, Wide, TickSeconds);
                const float place = camera.GetCamera(Wide, 1.0f).target.x;
                const float speed = (place - previousPlace) / TickSeconds;
                farthest = std::max(farthest, place - car.x);

                // No jump: the speed changes little by little.
                EXPECT_LT(speed, Speed * 1.25f);
                EXPECT_NEAR(speed, previousSpeed, 1.5f);
                previousPlace = place;
                previousSpeed = speed;
            }
            EXPECT_NEAR(camera.GetCamera(Wide, 1.0f).target.x, car.x, 0.1f);

            return farthest;
        };

        EXPECT_LT(hit(0.0f), 0.01f);
        EXPECT_GT(hit(Speed), 0.4f);
        EXPECT_LT(hit(Speed), 0.75f);
    }

    TEST(LevelCameraTests, ZoomsSoftlyBetweenItsLimits)
    {
        const auto getWidth = [](const LevelCamera& camera)
        { return FindGroundPoint(camera, Wide, {1.0f, 0.0f}).x - FindGroundPoint(camera, Wide, {-1.0f, 0.0f}).x; };
        const auto wait = [](LevelCamera& camera)
        {
            for (int tick = 0; tick < 120; ++tick)
                camera.Update(glm::vec3(0.0f), Wide, TickSeconds);
        };
        LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide);

        camera.Zoom(1.0f);
        EXPECT_NEAR(getWidth(camera), 46.0f, Tolerance);
        camera.Update(glm::vec3(0.0f), Wide, TickSeconds);
        EXPECT_LT(getWidth(camera), 46.0f);
        EXPECT_GT(getWidth(camera), 44.0f);
        wait(camera);
        EXPECT_NEAR(getWidth(camera), 40.0f, 0.1f);

        camera.Zoom(100.0f);
        wait(camera);
        EXPECT_NEAR(getWidth(camera), 23.0f, Tolerance);

        camera.Zoom(-100.0f);
        wait(camera);
        EXPECT_NEAR(getWidth(camera), 46.0f, Tolerance);

        // The start of the level does not change what the player has chosen.
        camera.ToggleZoom();
        camera.Reset(glm::vec3(0.0f), Wide);
        EXPECT_NEAR(getWidth(camera), 23.0f, Tolerance);
        camera.ToggleZoom();
        wait(camera);
        EXPECT_NEAR(getWidth(camera), 46.0f, Tolerance);
    }

    TEST(LevelCameraTests, NeverLooksOverTheEdgeWhileItGoesAway)
    {
        const glm::vec3 corner(-58.0f, 0.0f, -30.0f);
        LevelCamera camera = CreateCameraAt(corner, Wide);
        camera.ToggleZoom();
        camera.Reset(corner, Wide);

        camera.ToggleZoom();
        for (int tick = 0; tick < 60; ++tick)
        {
            camera.Update(corner, Wide, TickSeconds);
            EXPECT_GT(FindGroundPoint(camera, Wide, {-1.0f, 0.0f}).x, -62.0f - Tolerance);
            EXPECT_GT(FindGroundPoint(camera, Wide, {0.0f, 1.0f}).z, -34.0f - Tolerance);
        }
    }

    TEST(LevelCameraTests, NeverTurns)
    {
        const Renderer::Camera middle = CreateCameraAt(glm::vec3(0.0f), Wide).GetCamera(Wide, 1.0f);
        const Renderer::Camera corner = CreateCameraAt(glm::vec3(58.0f, 0.0f, -30.0f), Wide).GetCamera(Wide, 1.0f);

        EXPECT_NEAR(glm::distance(middle.target - middle.position, corner.target - corner.position), 0.0f, Tolerance);
    }

    TEST(LevelCameraTests, LookingDownShowsAsMuchAsAScoutSees)
    {
        constexpr LevelSize HugeLevel{.width = 300.0f, .depth = 300.0f};
        LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide, HugeLevel);
        const auto look = [&](const glm::vec2& side)
        {
            camera.Look(side);
            for (int tick = 0; tick < 180; ++tick)
                camera.Update(glm::vec3(0.0f), Wide, TickSeconds);
        };
        EXPECT_LT(FindGroundPoint(camera, Wide, {0.0f, -1.0f}).z, 13.0f);

        look({0.0f, -1.0f});
        EXPECT_GT(FindGroundPoint(camera, Wide, {0.0f, -1.0f}).z, 19.0f);
        EXPECT_LT(FindPlaceInPicture(camera.GetCamera(Wide, 1.0f), Wide, glm::vec3(0.0f)).y, 0.8f); // The tank is still seen

        look({1.0f, 1.0f});
        EXPECT_NEAR(camera.GetCamera(Wide, 1.0f).target.x, ViewSettings{}.lookSide, Tolerance);
        EXPECT_NEAR(camera.GetCamera(Wide, 1.0f).target.z, -ViewSettings{}.lookUp, Tolerance);

        look({0.0f, 0.0f});
        EXPECT_NEAR(glm::length(camera.GetCamera(Wide, 1.0f).target), 0.0f, Tolerance);
    }

    TEST(LevelCameraTests, LookStopsAtTheEdgeOfTheLevel)
    {
        LevelCamera camera = CreateCameraAt(glm::vec3(0.0f, 0.0f, 30.0f), Wide);
        const glm::vec3 target = camera.GetCamera(Wide, 1.0f).target;
        camera.Look({0.0f, -1.0f});
        for (int tick = 0; tick < 180; ++tick)
            camera.Update(glm::vec3(0.0f, 0.0f, 30.0f), Wide, TickSeconds);

        EXPECT_NEAR(glm::distance(camera.GetCamera(Wide, 1.0f).target, target), 0.0f, Tolerance);
    }

    TEST(LevelCameraTests, WidestViewDoesNotDependOnTheZoom)
    {
        LevelCamera camera = CreateCameraAt(glm::vec3(0.0f), Wide);
        const Renderer::Camera wide = camera.GetWidestView(Wide);
        camera.ToggleZoom();
        camera.Reset(glm::vec3(0.0f), Wide);

        EXPECT_NEAR(glm::distance(camera.GetWidestView(Wide).position, wide.position), 0.0f, Tolerance);
        EXPECT_LT(camera.GetCamera(Wide, 1.0f).position.y, wide.position.y * 0.6f);
    }

    TEST(OverviewCameraTests, ShowsTheWholeLevel)
    {
        constexpr LevelSize DeepLevel{.width = 40.0f, .depth = 500.0f};
        for (const LevelSize size : {LargeLevel, DeepLevel})
            for (const float aspectRatio : {Wide, 1.0f})
            {
                const Renderer::Camera camera = CreateOverviewCamera(size, aspectRatio);
                const glm::vec2 corner =
                    FindPlaceInPicture(camera, aspectRatio, glm::vec3(size.width * 0.5f, 0.0f, -size.depth * 0.5f));

                // In the upper right part, and one of the two sides fills the picture almost.
                EXPECT_GT(std::min(corner.x, corner.y), 0.0f);
                EXPECT_LT(std::max(corner.x, corner.y), 1.0f);
                EXPECT_GT(std::max(corner.x, corner.y), 0.75f);
            }
    }
}
