#include "Gameplay/TankDriving.h"
#include "Gameplay/WaterEffects.h"
#include "World/Components.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A brook flows from the left to the right through the origin. The tank points up on the screen, to -Z.
    class WaterEffectsTests : public testing::Test
    {
    protected:
        using MarkKind = Renderer::SurfaceMark::Kind;

        static constexpr float TickTime = 1.0f / 60.0f;

        WaterEffectsTests()
        {
            constexpr std::array Points{glm::vec2(-18.0f, 0.0f), glm::vec2(18.0f, 0.0f)};
            m_ground.DigBrook(Points, 3.5f, {});

            TankRig rig;
            rig.hullSize = glm::vec2(2.4f, 4.2f);
            rig.tracks[LeftSide].contact = TankRig::Contact{.middle = {-1.0f, 0.0f}, .size = {0.4f, 2.6f}};
            rig.tracks[RightSide].contact = TankRig::Contact{.middle = {1.0f, 0.0f}, .size = {0.4f, 2.6f}};
            m_registry.emplace<TankRig>(m_tank, rig);
            m_registry.emplace<TankTracks>(m_tank);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<WaterEffects>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
        }

        void Drive(float startZ, float speed, float seconds)
        {
            auto& position = m_registry.get<World::Placement>(m_tank).position;
            position = glm::vec3(0.0f, 0.0f, startZ);
            for (float time = 0.0f; time < seconds; time += TickTime)
            {
                position.z -= speed * TickTime;
                auto& tracks = m_registry.get<TankTracks>(m_tank);
                tracks.previousDistances = tracks.distances;
                for (float& distance : tracks.distances)
                    distance += speed * TickTime;
                m_waterMotion.StartTick();
                AddWaterEffects(m_registry, m_ground, TickTime, m_random, m_puffs, m_debris, m_marks, m_waterMotion);
            }
        }

        [[nodiscard]] std::vector<Renderer::SurfaceMark> GetMarks(MarkKind kind) const
        {
            std::vector<Renderer::SurfaceMark> marks;
            m_marks.Collect(1.0f, marks);
            std::erase_if(marks, [kind](const Renderer::SurfaceMark& mark) { return mark.kind != kind; });

            return marks;
        }

        void Clear()
        {
            m_puffs.Clear();
            m_debris.Clear();
            m_marks.Clear();
        }

        entt::registry m_registry;
        entt::entity m_tank = m_registry.create();
        World::GroundMap m_ground{glm::vec2(40.0f, 24.0f)};
        Core::RandomGenerator m_random{1};
        PuffCloud m_puffs;
        FlyingDebris m_debris;
        SurfaceMarks m_marks;
        WaterMotion m_waterMotion;
    };

    TEST_F(WaterEffectsTests, TankPushesTheWaterUpInFrontAndDownBehind)
    {
        Drive(0.0f, 0.0f, 0.5f);
        EXPECT_TRUE(m_waterMotion.GetPushes().empty()); // One that stands makes no waves

        Drive(0.0f, 6.0f, TickTime * 0.5f);
        const std::vector<Renderer::WaterPush>& pushes = m_waterMotion.GetPushes();
        EXPECT_TRUE(std::ranges::any_of(pushes, [](const Renderer::WaterPush& push) { return push.speed > 0.0f; }));
        for (const Renderer::WaterPush& push : pushes)
            if (push.balance == 0.0f) // Not the splash
                EXPECT_EQ(push.speed > 0.0f, push.place.y < 0.0f);
    }

    TEST_F(WaterEffectsTests, NothingHappensOnTheMeadow)
    {
        Drive(11.0f, 4.0f, 1.0f);

        EXPECT_TRUE(m_waterMotion.GetPushes().empty());

        EXPECT_EQ(m_puffs.GetCount(), 0);
        EXPECT_EQ(m_debris.GetCount(), 0);
        EXPECT_EQ(m_marks.GetCount(), 0);
    }

    TEST_F(WaterEffectsTests, FastTankSplashesMoreThanASlowOne)
    {
        Drive(4.0f, 2.0f, 0.75f); // Both drive 1.5 m
        const std::size_t slowCount = m_debris.GetCount();

        Clear();
        m_registry.replace<WaterEffects>(m_tank);
        Drive(4.0f, 8.0f, 0.1875f);

        EXPECT_GT(slowCount, 0);
        EXPECT_GT(m_debris.GetCount(), slowCount * 2);
        EXPECT_FALSE(GetMarks(MarkKind::Foam).empty());
    }

    TEST_F(WaterEffectsTests, WaterRunsUpAgainstAStandingTank)
    {
        Drive(0.0f, 0.0f, 2.0f);

        // The current comes from the left.
        const std::vector<Renderer::SurfaceMark> foam = GetMarks(MarkKind::Foam);
        ASSERT_FALSE(foam.empty());
        EXPECT_TRUE(std::ranges::all_of(foam, [](const Renderer::SurfaceMark& mark) { return mark.place.x < 0.2f; }));
        EXPECT_EQ(m_puffs.GetCount(), 0);
    }

    TEST_F(WaterEffectsTests, TracksAreWetOnlyBehindTheBrook)
    {
        Drive(8.0f, 4.0f, 4.5f); // To -10

        // The drops from the hull may also wet the bank in front of the brook, but their spots are smaller.
        constexpr float MinPrintHalfWidth = 0.2f;
        std::vector<Renderer::SurfaceMark> wet = GetMarks(MarkKind::WetGround);
        std::erase_if(wet, [](const Renderer::SurfaceMark& mark) { return mark.halfSize.x < MinPrintHalfWidth; });
        ASSERT_GT(wet.size(), 20);
        for (const Renderer::SurfaceMark& mark : wet)
            EXPECT_LT(mark.place.y, 0.0f);

        // The prints become fainter and stop.
        EXPECT_LT(GetWetness(m_registry.get<WaterEffects>(m_tank).tracks[LeftSide]), 0.3f);
    }

    TEST_F(WaterEffectsTests, HullDripsForAWhile)
    {
        Drive(0.0f, 0.0f, 0.5f);
        Clear();
        Drive(8.0f, 0.0f, 0.5f);
        EXPECT_GT(m_debris.GetCount(), 5);

        Drive(8.0f, 0.0f, 4.0f);
        Clear();
        Drive(8.0f, 0.0f, 1.0f);
        EXPECT_EQ(m_debris.GetCount(), 0);
    }
}
