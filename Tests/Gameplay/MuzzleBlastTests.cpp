#include "Gameplay/HullSway.h"
#include "Gameplay/MuzzleBlast.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"

#include <glm/trigonometric.hpp>
#include <gtest/gtest.h>

namespace SmallCaliber::Gameplay
{
    class MuzzleBlastTests : public testing::Test
    {
    protected:
        MuzzleBlastTests()
        {
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankTurret>(m_tank);
            m_registry.emplace<HullSway>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
        }

        void Fire()
        {
            m_waterMotion.StartTick();
            AddMuzzleBlast(m_registry, Shot{.tank = m_tank, .muzzle = glm::vec3(0.0f, 1.5f, -3.0f)}, m_ground, m_random,
                           m_glows, m_puffs, m_waves, m_waterMotion);
        }

        entt::registry m_registry;
        const entt::entity m_tank = m_registry.create();
        Core::RandomGenerator m_random;
        FlyingGlows m_glows;
        PuffCloud m_puffs;
        ShockWaves m_waves;
        WaterMotion m_waterMotion;
        World::GroundMap m_ground{glm::vec2(64.0f)};
    };

    TEST_F(MuzzleBlastTests, ShotGivesFireLightAndSmoke)
    {
        Fire();
        Renderer::Scene scene;
        m_glows.Collect(1.0f, scene);

        EXPECT_GT(scene.glows.size(), 10);
        ASSERT_EQ(scene.lamps.size(), 1);
        EXPECT_LT(scene.lamps[0].position.z, -3.0f); // Before the barrel
        EXPECT_GT(m_puffs.GetCount(), 0);
        EXPECT_EQ(m_waves.GetBlasts().size(), 1);
        EXPECT_TRUE(m_waterMotion.GetPushes().empty()); // No water is near

        // The flash is short, only sparks are left.
        m_glows.Update(0.2f);
        m_glows.Collect(1.0f, scene);
        EXPECT_TRUE(scene.lamps.empty());
    }

    TEST_F(MuzzleBlastTests, HullSwaysAwayFromTheShot)
    {
        Fire();
        const HullTilt forward = m_registry.get<HullSway>(m_tank).tiltSpeed;
        EXPECT_GT(forward.pitch, 0.0f); // The front rises
        EXPECT_NEAR(forward.roll, 0.0f, 1e-5f);

        m_registry.replace<HullSway>(m_tank);
        m_registry.get<TankTurret>(m_tank).heading = glm::radians(90.0f); // To the left
        Fire();
        const HullTilt sideways = m_registry.get<HullSway>(m_tank).tiltSpeed;
        EXPECT_NEAR(sideways.pitch, 0.0f, 1e-5f);
        EXPECT_LT(sideways.roll, 0.0f); // The left side rises
    }
}
