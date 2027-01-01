#include "Gameplay/AimMarks.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr std::size_t CrossMarkCount = 10; // Four lines and a dot, each with its dark edge
        constexpr float Height = 1.5f;

        std::vector<Renderer::Mark> CreateMarks(const glm::vec3& aimPoint, float heading, const AimLook& look = {},
                                                const Renderer::Camera& camera = {})
        {
            std::vector<Renderer::Mark> marks;
            AddAimMarks(aimPoint,
                        BarrelView{.position = glm::vec3(0.0f, Height, 0.0f), .heading = heading, .muzzleDistance = 2.0f},
                        look, camera, marks);

            return marks;
        }
    }

    TEST(AimMarksTests, LineGoesFromTheBarrelToTheAim)
    {
        const std::vector<Renderer::Mark> marks = CreateMarks({-10.0f, Height, 0.0f}, glm::radians(90.0f));
        ASSERT_GT(marks.size(), CrossMarkCount);

        for (std::size_t index = 0; index < marks.size() - CrossMarkCount; ++index)
        {
            EXPECT_NEAR(marks[index].position.z, 0.0f, 1e-4f);
            EXPECT_LT(marks[index].position.x + marks[index].halfHeight, -2.0f); // Outside of the barrel...
            EXPECT_GT(marks[index].position.x - marks[index].halfHeight, -9.0f); // ...and before the cross
        }
    }

    TEST(AimMarksTests, LineShowsTheBarrelAndNotTheAim)
    {
        // The barrel still points up on the screen, the aim is already on the left.
        const std::vector<Renderer::Mark> marks = CreateMarks({-10.0f, Height, 0.0f}, 0.0f);

        EXPECT_NEAR(marks.front().position.x, 0.0f, 1e-4f);
        EXPECT_LT(marks.front().position.z, -2.0f);
    }

    TEST(AimMarksTests, LineGoesDownToAnAimOnTheGround)
    {
        const std::vector<Renderer::Mark> marks = CreateMarks(glm::vec3(0.0f, 0.0f, -14.0f), 0.0f);
        const Renderer::Mark& line = marks.at(0);

        EXPECT_LT(line.up.y, 0.0f);
        EXPECT_NEAR(glm::length(line.up), 1.0f, 1e-4f);
        EXPECT_GT((line.position + line.up * line.halfHeight).y, 0.0f);
    }

    TEST(AimMarksTests, NoLineToAnAimAtTheBarrel)
    {
        EXPECT_EQ(CreateMarks({0.0f, Height, -2.5f}, 0.0f).size(), CrossMarkCount);
    }

    TEST(AimMarksTests, CrossIsAroundTheAim)
    {
        const glm::vec3 aimPoint(4.0f, Height, -12.0f);
        const std::vector<Renderer::Mark> marks = CreateMarks(aimPoint, 0.0f);
        ASSERT_GE(marks.size(), CrossMarkCount);

        glm::vec3 sum(0.0f);
        for (std::size_t index = marks.size() - CrossMarkCount; index < marks.size(); ++index)
            sum += marks[index].position - aimPoint;

        EXPECT_NEAR(glm::length(sum), 0.0f, 1e-4f);
        EXPECT_EQ(marks.back().position, aimPoint); // The dot
    }

    TEST(AimMarksTests, CrossFacesTheScreenAndTheLineLiesFlat)
    {
        const Renderer::Camera camera{.position = glm::vec3(0.0f, 30.0f, 20.0f), .target = glm::vec3(0.0f)};
        const std::vector<Renderer::Mark> marks = CreateMarks({0.0f, Height, -9.0f}, 0.0f, {}, camera);

        // Every front has to point back to the camera: otherwise the renderer would not draw the mark.
        const glm::vec3 toCamera = glm::normalize(camera.position - camera.target);
        for (std::size_t index = 0; index < marks.size(); ++index)
        {
            const glm::vec3 front = glm::cross(marks[index].right, marks[index].up);
            const bool isCross = index >= marks.size() - CrossMarkCount;
            EXPECT_NEAR(glm::distance(front, isCross ? toCamera : glm::normalize(glm::vec3(0.0f, front.y, front.z))), 0.0f,
                        1e-4f);
            EXPECT_GT(glm::dot(front, toCamera), 0.1f);
        }
    }

    TEST(AimMarksTests, CrossIsLargerAndPalerWhileTheGunIsLoaded)
    {
        // Without a line. The first four marks are the edges of the lines, the next one is the upper line.
        const auto findUpperLine = [](const AimLook& look) { return CreateMarks(glm::vec3(0.0f), 0.0f, look).at(4); };
        const Renderer::Mark loaded = findUpperLine({});
        const Renderer::Mark fired = findUpperLine({.reloading = 1.0f});

        EXPECT_GT(glm::length(fired.position), glm::length(loaded.position));
        EXPECT_LT(fired.color.a, loaded.color.a);
        EXPECT_NEAR(glm::length(findUpperLine({.size = 2.0f}).position), 2.0f * glm::length(loaded.position), 1e-4f);

        // No line crosses the flash.
        EXPECT_FLOAT_EQ(CreateMarks({0.0f, Height, -12.0f}, 0.0f, {.reloading = 1.0f}).front().color.a, 0.0f);
    }

    TEST(AimMarksTests, CrossTurnsRedWithAWhiteEdgeOnAnEnemy)
    {
        const std::vector<Renderer::Mark> free = CreateMarks(glm::vec3(0.0f), 0.0f);
        const std::vector<Renderer::Mark> locked = CreateMarks(glm::vec3(0.0f), 0.0f, {.lockShare = 1.0f});

        EXPECT_EQ(free.back().color, glm::vec4(1.0f));
        EXPECT_GT(locked.back().color.r, locked.back().color.g * 3.0f);
        EXPECT_EQ(free.front().color.r, 0.0f);
        EXPECT_EQ(locked.front().color, glm::vec4(1.0f));
    }

    TEST(AimMarksTests, CornersCloseAroundTheTarget)
    {
        const TargetBox target{.position = glm::vec3(5.0f, 0.0f, 2.0f), .heading = 0.4f, .size = glm::vec3(2.6f, 2.0f, 3.4f)};
        const auto findWidth = [&target](float share)
        {
            std::vector<Renderer::Mark> marks;
            AddTargetCorners(target, share, {}, marks);
            EXPECT_EQ(marks.size(), 16); // Four corners with two strokes, each with its edge
            float lowest = target.position.x;
            float highest = target.position.x;
            for (const Renderer::Mark& mark : marks)
            {
                lowest = std::min(lowest, mark.position.x);
                highest = std::max(highest, mark.position.x);
            }

            return highest - lowest;
        };

        EXPECT_GT(findWidth(1.0f), 2.6f);
        EXPECT_LT(findWidth(1.0f), 5.0f);
        EXPECT_GT(findWidth(0.1f), findWidth(1.0f) + 0.5f);

        std::vector<Renderer::Mark> marks;
        AddTargetCorners(target, 0.0f, {}, marks);
        EXPECT_TRUE(marks.empty());
    }

    TEST(AimMarksTests, HitCrossOfADestroyedEnemyIsRedAndStaysLonger)
    {
        const auto create = [](float age, bool isDestroyed)
        {
            std::vector<Renderer::Mark> marks;
            AddHitCross(glm::vec3(0.0f), 1.0f, age, isDestroyed, {}, marks);

            return marks;
        };

        ASSERT_EQ(create(0.2f, false).size(), 8);
        EXPECT_EQ(create(0.2f, false).back().color, glm::vec4(1.0f));
        EXPECT_LT(create(0.2f, true).back().color.g, 0.5f);
        EXPECT_GT(glm::length(create(0.2f, false).back().position), glm::length(create(0.0f, false).back().position));
        EXPECT_TRUE(create(0.6f, false).empty());
        EXPECT_FALSE(create(0.6f, true).empty());
        EXPECT_TRUE(create(1.0f, true).empty());
    }
}
