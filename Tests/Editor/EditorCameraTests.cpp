#include "Editor/EditorCamera.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Editor
{
    namespace
    {
        constexpr float Wide = 16.0f / 9.0f;
        constexpr World::LevelSize Size{.width = 116.0f, .depth = 60.0f};

        EditorCamera CreateCamera(const glm::vec3& point)
        {
            EditorCamera camera;
            camera.SetLevelSize(Size);
            camera.Reset(point);

            return camera;
        }

        glm::vec3 FindGround(const EditorCamera& camera, const glm::vec2& place)
        {
            return Renderer::FindPointAtHeight(camera.GetCamera(Wide), Wide, place, 0.0f);
        }
    }

    TEST(EditorCameraTests, BeginsWithTheViewOfThePlayer)
    {
        const EditorCamera camera = CreateCamera(glm::vec3(5.0f, 0.0f, 3.0f));
        const Renderer::Camera view = camera.GetCamera(Wide);
        const Renderer::Camera playerView = camera.GetPlayerCamera(Wide);

        EXPECT_LT(glm::distance(view.position, playerView.position), 0.01f);
        EXPECT_FALSE(camera.IsFartherThanPlayer());
    }

    TEST(EditorCameraTests, ZoomKeepsThePointUnderTheMouse)
    {
        constexpr glm::vec2 Place(0.5f, -0.4f);
        EditorCamera camera = CreateCamera(glm::vec3(0.0f));
        const glm::vec3 point = FindGround(camera, Place);

        // Also on the way there.
        camera.Zoom(3.0f, Place, Wide);
        for (int frame = 0; frame < 60; ++frame)
        {
            camera.Update(1.0f / 60.0f);
            EXPECT_LT(glm::distance(FindGround(camera, Place), point), 0.05f);
        }
        EXPECT_LT(camera.GetCamera(Wide).position.y, CreateCamera(glm::vec3(0.0f)).GetCamera(Wide).position.y * 0.7f);
    }

    TEST(EditorCameraTests, DraggedPointFollowsTheMouse)
    {
        constexpr glm::vec2 Place(-0.3f, 0.2f);
        EditorCamera camera = CreateCamera(glm::vec3(0.0f));
        const glm::vec3 point = FindGround(camera, glm::vec2(0.0f));

        camera.Drag(point, Place, Wide);

        EXPECT_LT(glm::distance(FindGround(camera, Place), point), 0.05f);
    }

    TEST(EditorCameraTests, WholeLevelIsSeen)
    {
        for (const float aspectRatio : {Wide, 1.0f, 2.4f})
            for (const World::LevelSize size : {Size, World::LevelSize{.width = 70.0f, .depth = 150.0f}})
            {
                EditorCamera camera;
                camera.SetLevelSize(size);
                camera.Reset(glm::vec3(20.0f, 0.0f, 10.0f));
                camera.ShowWholeLevel(aspectRatio);
                camera.Update(10.0f);

                const Renderer::Camera view = camera.GetCamera(aspectRatio);
                for (const float x : {-0.5f, 0.5f})
                    for (const float z : {-0.5f, 0.5f})
                    {
                        const glm::vec4 corner = Renderer::CalculateViewProjection(view, aspectRatio) *
                                                 glm::vec4(x * size.width, 0.0f, z * size.depth, 1.0f);
                        EXPECT_LT(std::max(std::abs(corner.x), std::abs(corner.y)), corner.w);
                        EXPECT_GT(corner.z, 0.0f); // Not behind the far distance
                    }
            }
    }

    TEST(EditorCameraTests, NeverLosesTheLevel)
    {
        EditorCamera camera = CreateCamera(glm::vec3(0.0f));
        camera.Move(glm::vec2(1.0f, 1.0f), 1000.0f);
        camera.Zoom(-1000.0f, glm::vec2(0.0f), Wide);
        camera.Update(10.0f);

        const Renderer::Camera view = camera.GetCamera(Wide);
        EXPECT_LT(view.target.x, Size.width * 0.5f + 30.0f);
        EXPECT_LT(view.target.z, Size.depth * 0.5f + 30.0f);
        EXPECT_LT(view.position.y, 300.0f);

        camera.Zoom(1000.0f, glm::vec2(0.0f), Wide);
        camera.Update(10.0f);
        EXPECT_GT(camera.GetCamera(Wide).position.y, 5.0f);
    }
}
