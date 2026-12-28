#include "Gameplay/SurfaceMarks.h"

#include <gtest/gtest.h>

#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr float TickTime = 1.0f / 60.0f;

        void Wait(SurfaceMarks& marks, float seconds)
        {
            for (float time = 0.0f; time < seconds; time += TickTime)
                marks.Update(TickTime);
        }

        Renderer::SurfaceMark GetMark(const SurfaceMarks& marks, float interpolationFactor = 1.0f)
        {
            std::vector<Renderer::SurfaceMark> list;
            marks.Collect(interpolationFactor, list);

            return list.at(0);
        }
    }

    TEST(SurfaceMarksTests, OnlyTheCurrentCarriesAnOldMark)
    {
        SurfaceMarks marks;
        marks.Add(MovingMark{.velocity = {3.0f, 0.0f}, .current = {0.0f, 0.5f}, .lifeTime = 20.0f});

        Wait(marks, 5.0f);
        const glm::vec2 place = GetMark(marks).place;
        Wait(marks, 2.0f);
        const glm::vec2 way = GetMark(marks).place - place;

        EXPECT_GT(place.x, 1.0f);
        EXPECT_NEAR(way.x, 0.0f, 0.01f);
        EXPECT_NEAR(way.y, 1.0f, 0.02f);
    }

    TEST(SurfaceMarksTests, MarkGrowsAndDisappears)
    {
        SurfaceMarks marks;
        marks.Add(MovingMark{.startHalfSize = glm::vec2(0.2f), .endHalfSize = glm::vec2(1.0f), .lifeTime = 1.0f});

        Wait(marks, 0.3f);
        const Renderer::SurfaceMark young = GetMark(marks);
        Wait(marks, 0.5f);
        EXPECT_GT(GetMark(marks).halfSize.x, young.halfSize.x);
        EXPECT_GT(GetMark(marks).age, young.age);

        Wait(marks, 0.3f);
        EXPECT_EQ(marks.GetCount(), 0);
    }

    TEST(SurfaceMarksTests, MarkIsDrawnBetweenItsLastTwoPlaces)
    {
        SurfaceMarks marks;
        marks.Add(MovingMark{.current = {60.0f, 0.0f}, .lifeTime = 5.0f});
        marks.Update(TickTime);

        EXPECT_NEAR(GetMark(marks, 0.0f).place.x, 0.0f, 1e-4f);
        EXPECT_NEAR(GetMark(marks, 0.5f).place.x, 0.5f, 1e-4f);
    }
}
