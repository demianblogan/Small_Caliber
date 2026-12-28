#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankStance.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <array>

namespace SmallCaliber::Gameplay
{
    // A brook flows from the left to the right through the origin.
    class TankStanceTests : public testing::Test
    {
    protected:
        TankStanceTests()
        {
            constexpr std::array Points{glm::vec2(-18.0f, 0.0f), glm::vec2(18.0f, 0.0f)};
            m_ground.DigBrook(Points, 3.5f, {});

            TankRig rig;
            rig.tracks[LeftSide].contact = TankRig::Contact{.middle = glm::vec2(-1.0f, 0.0f), .size = glm::vec2(0.4f, 2.6f)};
            rig.tracks[RightSide].contact = TankRig::Contact{.middle = glm::vec2(1.0f, 0.0f), .size = glm::vec2(0.4f, 2.6f)};
            m_registry.emplace<TankRig>(m_tank, rig);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<World::Stance>(m_tank);
        }

        World::Lean Put(float z, float heading)
        {
            m_registry.emplace_or_replace<World::Placement>(
                m_tank, World::Placement{.position = glm::vec3(0.0f, 0.0f, z), .heading = heading});
            PutTanksOnGround(m_registry, m_ground);

            return m_registry.get<World::Stance>(m_tank).lean;
        }

        [[nodiscard]] float GetSpeedShare() const
        {
            return m_registry.get<TankDrive>(m_tank).groundSpeedShare;
        }

        entt::registry m_registry;
        entt::entity m_tank = m_registry.create();
        World::GroundMap m_ground{glm::vec2(40.0f, 20.0f)};
    };

    TEST_F(TankStanceTests, StandsUprightOnTheMeadow)
    {
        const World::Lean lean = Put(7.0f, 0.0f);

        EXPECT_FLOAT_EQ(lean.height, 0.0f);
        EXPECT_FLOAT_EQ(lean.pitch, 0.0f);
        EXPECT_FLOAT_EQ(lean.roll, 0.0f);
        EXPECT_FLOAT_EQ(GetSpeedShare(), 1.0f);
    }

    TEST_F(TankStanceTests, StandsLowerAndIsSlowerInTheBrook)
    {
        const World::Lean lean = Put(0.0f, glm::radians(90.0f)); // Along the brook

        EXPECT_LT(lean.height, -0.25f);
        EXPECT_NEAR(GetSpeedShare(), 0.85f, 0.01f);
    }

    // At the heading 0 the front points to -Z.
    TEST_F(TankStanceTests, LeansOnTheBanks)
    {
        EXPECT_LT(Put(2.0f, 0.0f).pitch, glm::radians(-3.0f)); // Drives in: the front is down
        EXPECT_GT(Put(-2.0f, 0.0f).pitch, glm::radians(3.0f)); // Drives out
        EXPECT_GT(Put(2.0f, glm::radians(180.0f)).pitch, glm::radians(3.0f));

        // Turned to the left, its right side is up on the screen, where the water is.
        EXPECT_LT(Put(1.8f, glm::radians(90.0f)).roll, glm::radians(-3.0f));
    }

    TEST_F(TankStanceTests, RemembersTheLastTick)
    {
        const World::Lean first = Put(0.0f, 0.0f);
        Put(7.0f, 0.0f);

        EXPECT_FLOAT_EQ(m_registry.get<World::Stance>(m_tank).previousLean.height, first.height);
    }

    TEST_F(TankStanceTests, DrivesOverABridge)
    {
        m_ground.AddBridge(World::Bridge{.heading = glm::radians(90.0f)});

        const World::Lean lean = Put(0.0f, 0.0f);
        EXPECT_NEAR(lean.height, 0.54f, 0.05f);
        EXPECT_NEAR(lean.pitch, 0.0f, 0.001f);
        EXPECT_FLOAT_EQ(GetSpeedShare(), 1.0f); // It is not in the water

        EXPECT_GT(Put(3.7f, 0.0f).pitch, glm::radians(3.0f)); // Up the ramp
        EXPECT_LT(Put(-3.7f, 0.0f).pitch, glm::radians(-3.0f));
    }
}
