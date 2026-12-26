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

        std::vector<Renderer::Mark> CreateMarks(const glm::vec3& aimPoint, float heading)
        {
            std::vector<Renderer::Mark> marks;
            AddAimMarks(aimPoint,
                        BarrelView{.position = glm::vec3(0.0f, Height, 0.0f), .heading = heading, .muzzleDistance = 2.0f},
                        marks);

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

    TEST(AimMarksTests, EverySideIsSeenFromAbove)
    {
        // Otherwise the renderer would take the mark for its rear side and not draw it.
        for (const Renderer::Mark& mark : CreateMarks({3.0f, Height, 9.0f}, 2.5f))
            EXPECT_NEAR(glm::cross(mark.right, mark.up).y, 1.0f, 1e-4f);
    }
}
