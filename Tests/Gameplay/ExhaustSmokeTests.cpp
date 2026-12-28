#include "Gameplay/ExhaustSmoke.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TrackEffects.h"
#include "World/Components.h"

#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <numbers>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A tank at the origin whose exhaust pipe ends at the left side behind it.
    class ExhaustSmokeTests : public testing::Test
    {
    protected:
        ExhaustSmokeTests()
        {
            m_tank = m_registry.create();
            m_registry.emplace<TankRig>(m_tank, TankRig{.exhaust = {-0.5f, 1.0f, 2.0f}});
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TrackEffects>(m_tank);
            m_registry.emplace<ExhaustSmoke>(m_tank);
            m_registry.emplace<World::Placement>(m_tank);
        }

        // For one second.
        std::vector<Renderer::Puff> Smoke(float strain, float heading = 0.0f)
        {
            m_registry.get<TrackEffects>(m_tank).strain = strain;
            m_registry.get<World::Placement>(m_tank).heading = heading;

            PuffCloud cloud;
            for (int tick = 0; tick < 60; ++tick)
                AddExhaustSmoke(m_registry, 1.0f / 60.0f, m_random, cloud);

            std::vector<Renderer::Puff> puffs;
            cloud.Collect(glm::vec3(0.0f, 1.0f, 0.0f), 1.0f, puffs);

            return puffs;
        }

        entt::registry m_registry;
        entt::entity m_tank = entt::null;
        Core::RandomGenerator m_random;
    };

    TEST_F(ExhaustSmokeTests, EngineSmokesAlsoWhenTheTankStands)
    {
        EXPECT_GT(Smoke(0.0f).size(), 3);
    }

    TEST_F(ExhaustSmokeTests, HardWorkMakesMoreAndDarkerSmoke)
    {
        const std::vector<Renderer::Puff> idle = Smoke(0.0f);
        const std::vector<Renderer::Puff> hard = Smoke(1.0f);

        EXPECT_GT(hard.size(), idle.size() * 2);
        EXPECT_LT(hard.front().color.x, idle.front().color.x);
    }

    TEST_F(ExhaustSmokeTests, SmokeComesOutOfThePipe)
    {
        constexpr float Tolerance = 0.1f;
        for (const Renderer::Puff& puff : Smoke(0.5f))
        {
            EXPECT_NEAR(puff.position.x, -0.5f, Tolerance);
            EXPECT_NEAR(puff.position.y, 1.0f, Tolerance);
            EXPECT_NEAR(puff.position.z, 2.0f, Tolerance);
        }

        // The tank points to the left: its rear is at the right and its left side below on the screen.
        for (const Renderer::Puff& puff : Smoke(0.5f, std::numbers::pi_v<float> / 2.0f))
        {
            EXPECT_NEAR(puff.position.x, 2.0f, Tolerance);
            EXPECT_NEAR(puff.position.z, 0.5f, Tolerance);
        }
    }
}
