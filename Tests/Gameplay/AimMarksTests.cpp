#include "Gameplay/AimMarks.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr std::size_t CrossMarkCount = 10; // Four lines and a dot, each with its dark edge
        constexpr float Height = 1.5f;

        std::vector<Renderer::Mark> CreateMarks(const glm::vec3& aimPoint, float heading, const AimSettings& settings = {},
                                                const Renderer::Camera& camera = {}, float reloading = 0.0f)
        {
            std::vector<Renderer::Mark> marks;
            AddAimMarks(aimPoint,
                        BarrelView{.position = glm::vec3(0.0f, Height, 0.0f), .heading = heading, .muzzleDistance = 2.0f},
                        settings, reloading, camera, marks);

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
        const std::vector<Renderer::Mark> marks =
            CreateMarks(glm::vec3(0.0f, 0.0f, -14.0f), 0.0f, AimSettings{.line = BarrelLine::Solid});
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

    TEST(AimMarksTests, EverythingIsSeenFromTheFront)
    {
        // Otherwise the renderer would take the mark for its rear side and not draw it.
        for (std::size_t shape = 0; shape < AimShapeNames.size(); ++shape)
            for (const AimPosition position : {AimPosition::Flat, AimPosition::FacingScreen})
            {
                const AimSettings settings{.shape = static_cast<AimShape>(shape), .position = position};
                for (const Renderer::Mark& mark : CreateMarks({3.0f, Height, 9.0f}, 2.5f, settings))
                {
                    EXPECT_GT(glm::cross(mark.right, mark.up).y, 0.1f);
                    EXPECT_GT(mark.halfWidth, 0.0f);
                    EXPECT_GT(mark.halfHeight, 0.0f);
                }
            }
    }

    TEST(AimMarksTests, AimCanFaceTheScreen)
    {
        const Renderer::Camera camera{.position = glm::vec3(0.0f, 30.0f, 20.0f), .target = glm::vec3(0.0f)};
        const std::vector<Renderer::Mark> marks =
            CreateMarks({0.0f, Height, -9.0f}, 0.0f, {.position = AimPosition::FacingScreen}, camera);

        // The front of the figure points back to the camera, the line still lies flat.
        const glm::vec3 front = glm::cross(marks.back().right, marks.back().up);
        EXPECT_NEAR(glm::distance(front, glm::normalize(camera.position - camera.target)), 0.0f, 1e-4f);
        EXPECT_NEAR(glm::cross(marks.front().right, marks.front().up).y, 1.0f, 1e-4f);
    }

    TEST(AimMarksTests, LineCanBeChosen)
    {
        const auto countLineMarks = [](BarrelLine line)
        { return CreateMarks({0.0f, Height, -12.0f}, 0.0f, {.line = line}).size() - CrossMarkCount; };

        EXPECT_EQ(countLineMarks(BarrelLine::None), 0);
        EXPECT_EQ(countLineMarks(BarrelLine::Solid), 2); // The dark edge and the color
        EXPECT_EQ(countLineMarks(BarrelLine::Fading), 2);
        EXPECT_GT(countLineMarks(BarrelLine::Dotted), 10);

        EXPECT_EQ(CreateMarks({0.0f, Height, -12.0f}, 0.0f, {.line = BarrelLine::Fading}).front().endOpacity, 0.0f);
    }

    TEST(AimMarksTests, CrossIsLargerAndPalerWhileTheGunIsLoaded)
    {
        const AimSettings settings{.line = BarrelLine::None};
        const Renderer::Mark loaded = CreateMarks(glm::vec3(0.0f), 0.0f, settings).at(CrossMarkCount / 2);
        const Renderer::Mark fired = CreateMarks(glm::vec3(0.0f), 0.0f, settings, {}, 1.0f).at(CrossMarkCount / 2);

        EXPECT_LT(fired.position.z, loaded.position.z); // The upper line is farther from the middle
        EXPECT_LT(fired.color.a, loaded.color.a);

        // No line crosses the flash.
        EXPECT_FLOAT_EQ(CreateMarks({0.0f, Height, -12.0f}, 0.0f, {}, {}, 1.0f).front().color.a, 0.0f);
    }

    TEST(AimMarksTests, SizeAndColorCanBeChosen)
    {
        // Without the line and the edge: the first of the five marks in the color is the upper line of the cross.
        const auto findUpperEnd = [](int size)
        {
            const std::vector<Renderer::Mark> marks =
                CreateMarks(glm::vec3(0.0f), 0.0f, {.color = AimColor::Red, .size = size, .line = BarrelLine::None});
            const Renderer::Mark& mark = marks.at(CrossMarkCount / 2);
            EXPECT_EQ(glm::vec3(mark.color), GetColor(AimColor::Red));

            return -mark.position.z + mark.halfHeight;
        };

        EXPECT_NEAR(findUpperEnd(200) - findUpperEnd(100), 1.1f, 1e-3f);
        EXPECT_NEAR(findUpperEnd(100) - findUpperEnd(50), 0.55f, 1e-3f);
    }
}
