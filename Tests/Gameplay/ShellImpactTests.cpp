#include "Gameplay/HullSway.h"
#include "Gameplay/ShellImpact.h"
#include "Gameplay/TankDriving.h"
#include "World/Components.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A meadow with a brook along Z at the left side.
    class ShellImpactTests : public testing::Test
    {
    protected:
        using Kind = Renderer::DebrisPiece::Kind;

        ShellImpactTests()
        {
            constexpr std::array Points{glm::vec2(-10.0f, 30.0f), glm::vec2(-10.0f, -30.0f)};
            m_ground.DigBrook(Points, 4.0f, {});
            m_waterMotion.StartTick();
        }

        void Explode(const ShellHit& hit)
        {
            ImpactEffects effects{.random = m_random,
                                  .glows = m_glows,
                                  .puffs = m_puffs,
                                  .debris = m_debris,
                                  .marks = m_marks,
                                  .waves = m_waves,
                                  .waterMotion = m_waterMotion,
                                  .prints = m_prints};
            AddShellImpact(m_registry, hit, m_ground, effects);
        }

        entt::entity AddThing(Material material)
        {
            const entt::entity thing = m_registry.create();
            m_registry.emplace<Solid>(thing, Solid{.material = material, .bodies = {ThingBody}});

            return thing;
        }

        std::vector<Renderer::DebrisPiece> CollectPieces() const
        {
            std::vector<Renderer::DebrisPiece> pieces;
            m_debris.Collect(1.0f, pieces);

            return pieces;
        }

        std::ptrdiff_t CountPieces(Kind kind) const
        {
            return std::ranges::count(CollectPieces(), kind, &Renderer::DebrisPiece::kind);
        }

        static constexpr Physics::BodyHandle ThingBody{7};

        entt::registry m_registry;
        World::GroundMap m_ground{glm::vec2(64.0f)};
        Core::RandomGenerator m_random;
        FlyingGlows m_glows;
        PuffCloud m_puffs;
        FlyingDebris m_debris;
        SurfaceMarks m_marks;
        ShockWaves m_waves;
        WaterMotion m_waterMotion;
        std::vector<Renderer::TrackPrint> m_prints;
    };

    TEST_F(ShellImpactTests, MeadowBurnsAndThrowsUpEarthAndGrass)
    {
        Explode(ShellHit{.position = glm::vec3(5.0f, 0.0f, 3.0f)});

        EXPECT_GT(CountPieces(Kind::Clod), 0);
        EXPECT_GT(CountPieces(Kind::GrassShred), 0);
        EXPECT_GT(m_glows.GetCount(), 0);
        EXPECT_GT(m_puffs.GetCount(), 0);
        EXPECT_EQ(m_waves.GetBlasts().size(), 1);
        EXPECT_TRUE(m_waterMotion.GetPushes().empty());
        ASSERT_EQ(m_prints.size(), 1);
        EXPECT_EQ(m_prints[0].middle, glm::vec2(5.0f, 3.0f));
        EXPECT_GT(m_prints[0].burn, 0.0f);
    }

    TEST_F(ShellImpactTests, WaterSplashesAndDoesNotBurn)
    {
        Explode(ShellHit{.position = glm::vec3(-10.0f, 0.0f, 0.0f)});

        EXPECT_GT(CountPieces(Kind::Sheet), 0);
        EXPECT_FALSE(m_waterMotion.GetPushes().empty());
        EXPECT_EQ(m_glows.GetCount(), 0);
        EXPECT_TRUE(m_prints.empty());
    }

    TEST_F(ShellImpactTests, PiecesBelongToTheMaterialAndFlyBack)
    {
        AddThing(Material::Stone);
        Explode(ShellHit{.position = glm::vec3(5.0f, 1.5f, 0.0f), .side = glm::vec3(0.0f, 0.0f, 1.0f), .body = ThingBody});

        EXPECT_GT(CountPieces(Kind::Chip), 0);
        EXPECT_EQ(CountPieces(Kind::Clod), 0);
        EXPECT_TRUE(m_prints.empty());

        // The shell has come from +Z.
        m_debris.Update(0.3f);
        float sum = 0.0f;
        for (const Renderer::DebrisPiece& piece : CollectPieces())
            sum += piece.position.z;
        EXPECT_GT(sum, 0.0f);
    }

    TEST_F(ShellImpactTests, TankSwaysAwayFromTheHit)
    {
        const entt::entity tank = AddThing(Material::Metal);
        m_registry.emplace<TankDrive>(tank);
        m_registry.emplace<HullSway>(tank);
        m_registry.emplace<World::Placement>(tank);
        m_registry.emplace<World::Appearance>(tank);

        // Into its back, from +Z. The front goes down.
        Explode(ShellHit{.side = glm::vec3(0.0f, 0.0f, 1.0f), .body = ThingBody});
        EXPECT_LT(m_registry.get<HullSway>(tank).tiltSpeed.pitch, 0.0f);
        EXPECT_NEAR(m_registry.get<HullSway>(tank).tiltSpeed.roll, 0.0f, 1e-5f);

        // Into its left side. The left side rises.
        m_registry.replace<HullSway>(tank);
        Explode(ShellHit{.direction = glm::vec3(1.0f, 0.0f, 0.0f), .side = glm::vec3(-1.0f, 0.0f, 0.0f), .body = ThingBody});
        EXPECT_LT(m_registry.get<HullSway>(tank).tiltSpeed.roll, 0.0f);
    }

    TEST_F(ShellImpactTests, BridgeOverWaterIsMadeOfWood)
    {
        EXPECT_EQ(FindGroundMaterial(m_ground, glm::vec2(-10.0f, 0.0f)), Material::Water);
        EXPECT_EQ(FindGroundMaterial(m_ground, glm::vec2(5.0f, 0.0f)), Material::Meadow);

        m_ground.AddBridge(World::Bridge{.place = glm::vec2(-10.0f, 0.0f)});
        EXPECT_EQ(FindGroundMaterial(m_ground, glm::vec2(-10.0f, 0.0f)), Material::Wood);
    }
}
