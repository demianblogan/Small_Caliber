#include "Gameplay/DrivingMap.h"
#include "Gameplay/DrivingObstacle.h"
#include "Gameplay/Fires.h"
#include "Gameplay/HullSway.h"
#include "Gameplay/LooseParts.h"
#include "Gameplay/Player.h"
#include "Gameplay/Solid.h"
#include "Gameplay/TankDamage.h"
#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"
#include "Gameplay/TankTurret.h"
#include "Gameplay/TankWreck.h"
#include "Renderer/ModelData.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // The Scout of the game stands at the origin of a meadow and looks to -Z. A player shoots at it from the right.
    class TankDamageTests : public testing::Test
    {
    protected:
        static constexpr float Tick = 1.0f / 60.0f;

        void SetUp() override
        {
            const auto model = Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" / "Scout.glb");
            ASSERT_TRUE(model.has_value()) << model.error();
            auto rig = CreateTankRig(*model);
            ASSERT_TRUE(rig.has_value()) << rig.error();

            m_player = m_registry.create();
            m_registry.emplace<Player>(m_player, Player{.number = 0});
            m_playerBody = m_physics.AddMovingBox({.position = glm::vec3(12.0f, 0.0f, 0.0f), .size = glm::vec2(2.0f, 3.0f)});
            m_registry.emplace<Physics::BodyHandle>(m_player, m_playerBody);

            m_tank = m_registry.create();
            const Physics::BodyHandle body = m_physics.AddMovingBox({.size = rig->hullSize});
            m_registry.emplace<World::Placement>(m_tank);
            m_registry.emplace<World::PreviousPlacement>(m_tank);
            m_registry.emplace<World::Stance>(m_tank);
            m_registry.emplace<World::Appearance>(m_tank);
            m_registry.emplace<World::Pose>(m_tank, World::Pose{.nodeTransforms = rig->restTransforms});
            m_registry.emplace<Physics::BodyHandle>(m_tank, body);
            m_registry.emplace<Solid>(m_tank, Solid{.material = Material::Metal, .bodies = {body}});
            m_registry.emplace<TankTracks>(m_tank);
            m_registry.emplace<TankDrive>(m_tank);
            m_registry.emplace<TankTurret>(m_tank);
            m_registry.emplace<HullSway>(m_tank);
            m_registry.emplace<TankDamage>(m_tank, CreateTankDamage(EnemyKind::Scout));
            m_registry.emplace<TankRig>(m_tank, std::move(*rig));
            m_hit = ShellHit{.position = glm::vec3(1.3f, 1.3f, 0.2f),
                             .direction = glm::vec3(-1.0f, 0.0f, 0.0f),
                             .side = glm::vec3(1.0f, 0.0f, 0.0f),
                             .body = body,
                             .shooter = m_playerBody};
        }

        entt::entity Wreck(WreckKind kind)
        {
            return WreckTank(m_registry, m_physics, m_tank, m_hit, kind, m_ground, m_random);
        }

        void Wait(float seconds)
        {
            for (float time = 0.0f; time < seconds; time += Tick)
            {
                World::RememberPlacements(m_registry);
                MoveWrecks(m_registry, m_physics, m_ground, Tick, m_prints);
                MoveLooseParts(m_registry, m_ground, Tick);
                PoseWrecks(m_registry, 1.0f);
                PoseLooseParts(m_registry, 1.0f);
            }
        }

        // A tank like the enemy that drives to -Z, to the wreck.
        entt::entity AddPusher(float z)
        {
            const TankRig rig = m_registry.get<TankRig>(*m_registry.view<TankWreck>().begin());
            const glm::vec3 position(0.0f, 0.0f, z);
            const entt::entity tank = m_registry.create();
            m_registry.emplace<World::Placement>(tank, World::Placement{.position = position});
            m_registry.emplace<World::PreviousPlacement>(tank, World::PreviousPlacement{.position = position});
            m_registry.emplace<Physics::BodyHandle>(tank,
                                                    m_physics.AddMovingBox({.position = position, .size = rig.hullSize}));
            m_registry.emplace<TankDrive>(tank, TankDrive{.moveDirection = glm::vec2(0.0f, 1.0f)});
            m_registry.emplace<TankRig>(tank, rig);

            return tank;
        }

        void Push(float seconds)
        {
            for (float time = 0.0f; time < seconds; time += Tick)
            {
                World::RememberPlacements(m_registry);
                DriveTanks(m_registry, m_physics, Tick);
                m_physics.Step(Tick);
                MoveTanks(m_registry, m_physics, Tick);
                MoveWrecks(m_registry, m_physics, m_ground, Tick, m_prints);
            }
        }

        // Of the origin of a node in the world.
        glm::vec3 FindPlace(entt::entity entity, std::size_t node) const
        {
            return glm::vec3((World::CalculateTransform(m_registry, entity, 1.0f) *
                              CalculateNodeTransform(*m_registry.get<TankRig>(entity).shape,
                                                     m_registry.get<World::Pose>(entity).nodeTransforms, node))[3]);
        }

        entt::registry m_registry;
        Physics::PhysicsWorld m_physics;
        World::GroundMap m_ground{glm::vec2(64.0f)};
        Core::RandomGenerator m_random;
        std::vector<Renderer::TrackPrint> m_prints;
        entt::entity m_player = entt::null;
        entt::entity m_tank = entt::null;
        Physics::BodyHandle m_playerBody;
        ShellHit m_hit;
    };

    TEST_F(TankDamageTests, SecondShellDestroysScout)
    {
        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == m_tank);
    }

    TEST_F(TankDamageTests, HurtScoutDrivesSlowly)
    {
        EXPECT_FLOAT_EQ(m_registry.get<TankDrive>(m_tank).damageSpeedShare, 1.0f);
        (void)DamageTank(m_registry, m_hit, m_random);
        EXPECT_LT(m_registry.get<TankDrive>(m_tank).damageSpeedShare, 0.7f);
    }

    TEST_F(TankDamageTests, EnemiesDoNotHurtEachOther)
    {
        m_hit.shooter = Physics::BodyHandle{12345};
        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_FLOAT_EQ(m_registry.get<TankDamage>(m_tank).health, GetFullHealth(EnemyKind::Scout));
        EXPECT_FALSE(m_registry.all_of<World::HitMarks>(m_tank));
    }

    TEST_F(TankDamageTests, TenShellsOfEnemiesDestroyThePlayer)
    {
        m_registry.remove<Player>(m_player);
        m_registry.emplace<Player>(m_tank, Player{.number = 0});
        m_registry.replace<TankDamage>(m_tank, CreatePlayerDamage());
        const TankDrive& drive = m_registry.get<TankDrive>(m_tank);

        for (int hit = 1; hit <= 6; ++hit)
            EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_FLOAT_EQ(m_registry.get<TankDamage>(m_tank).health, 40.0f);
        EXPECT_FLOAT_EQ(drive.damageSpeedShare, 1.0f);

        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_LT(drive.damageSpeedShare, 0.7f); // 30 are left
        EXPECT_FALSE(m_registry.all_of<LooseParts>(m_tank));

        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == m_tank);
    }

    TEST_F(TankDamageTests, PlayersDoNotHurtEachOther)
    {
        m_registry.emplace<Player>(m_tank, Player{.number = 1});
        m_registry.replace<TankDamage>(m_tank, CreatePlayerDamage());

        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_FLOAT_EQ(m_registry.get<TankDamage>(m_tank).health, FullPlayerHealth);
    }

    TEST_F(TankDamageTests, MarkIsOnTheArmorAtTheSideThatWasHit)
    {
        (void)DamageTank(m_registry, m_hit, m_random);

        const std::vector<Renderer::HitMark>& marks = m_registry.get<World::HitMarks>(m_tank).marks;
        ASSERT_EQ(marks.size(), 1);
        EXPECT_GT(marks.front().position.x, 0.2f);
        EXPECT_NEAR(marks.front().position.z, 0.2f, 0.25f);
        EXPECT_EQ(m_registry.get<Burning>(m_tank).fires.size(), 1);
    }

    TEST_F(TankDamageTests, MarksAreOnTheHullAndOnTheTurret)
    {
        constexpr int HitCount = 60;

        const TankRig& rig = m_registry.get<TankRig>(m_tank);
        int hullCount = 0;
        for (int hit = 0; hit < HitCount; ++hit)
        {
            m_registry.replace<TankDamage>(m_tank, CreateTankDamage(EnemyKind::Scout));
            (void)DamageTank(m_registry, m_hit, m_random);
            const Renderer::HitMark& mark = m_registry.get<World::HitMarks>(m_tank).marks.back();
            hullCount += mark.node == rig.hull ? 1 : 0;
            EXPECT_GT(mark.position.x, 0.2f); // At the side from which the shell came
        }

        EXPECT_GT(hullCount, HitCount / 3);
        EXPECT_LT(hullCount, HitCount * 3 / 4);
    }

    TEST_F(TankDamageTests, FirstHitTearsOffTwoWheelsThatComeToRestOnTheGround)
    {
        (void)DamageTank(m_registry, m_hit, m_random);
        ASSERT_EQ(m_registry.get<LooseParts>(m_tank).parts.size(), 2);

        Wait(6.0f);
        for (const LoosePart& part : m_registry.get<LooseParts>(m_tank).parts)
        {
            EXPECT_TRUE(part.motion.isResting);
            EXPECT_LT(part.motion.position.y, 0.6f);

            const glm::vec3 place = FindPlace(m_tank, part.node);
            EXPECT_LT(glm::distance(place, part.motion.position), 0.3f);
        }
    }

    TEST_F(TankDamageTests, PartsFlyAwayFromTheirOwnPlace)
    {
        const TankRig& rig = m_registry.get<TankRig>(m_tank);
        const std::vector<glm::mat4> whole = m_registry.get<World::Pose>(m_tank).nodeTransforms;
        (void)DamageTank(m_registry, m_hit, m_random);
        PoseLooseParts(m_registry, 1.0f);

        for (const LoosePart& part : m_registry.get<LooseParts>(m_tank).parts)
        {
            const glm::mat4& now = m_registry.get<World::Pose>(m_tank).nodeTransforms[part.node];
            EXPECT_LT(glm::distance(glm::vec3(now[3]), glm::vec3(whole[part.node][3])), 0.001f);

            // Away from the middle of the tank, and not through it.
            const glm::vec2 place(part.motion.position.x, part.motion.position.z);
            EXPECT_GT(glm::dot(place, glm::vec2(part.motion.velocity.x, part.motion.velocity.z)), 0.0f);
        }
        EXPECT_TRUE(std::ranges::contains(m_registry.get<LooseParts>(m_tank).parts, *rig.spareWheel, &LoosePart::node));
    }

    TEST_F(TankDamageTests, WreckIsSolidButNoTankAnyMore)
    {
        const entt::entity wreck = Wreck(WreckKind::BurntOut);

        EXPECT_FALSE(m_registry.valid(m_tank));
        EXPECT_FALSE(m_registry.any_of<TankDrive>(wreck));
        const auto hit = m_physics.FindHit(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(-10.0f, 0.0f, 0.0f), m_playerBody);
        ASSERT_TRUE(hit.has_value());
        EXPECT_EQ(FindSolid(m_registry, hit->body), wreck);

        // More shells only leave marks.
        const std::size_t count = m_registry.get<World::HitMarks>(wreck).marks.size();
        EXPECT_TRUE(DamageTank(m_registry, m_hit, m_random) == entt::null);
        EXPECT_EQ(m_registry.get<World::HitMarks>(wreck).marks.size(), count + 1);

        Wait(8.0f);
        EXPECT_GT(m_registry.get<World::Appearance>(wreck).burn, 0.4f);
        EXPECT_LT(m_registry.get<World::Appearance>(wreck).burn, 1.0f);
    }

    TEST_F(TankDamageTests, TurretFliesAwayFromTheSideThatWasHit)
    {
        const entt::entity wreck = Wreck(WreckKind::LostTurret);
        const TankRig& rig = m_registry.get<TankRig>(wreck);
        Wait(0.5f);
        EXPECT_GT(FindPlace(wreck, rig.turret).y, 2.5f);

        Wait(2.0f);
        const glm::vec3 place = FindPlace(wreck, rig.turret);
        EXPECT_LT(place.x, -2.0f);
        EXPECT_LT(place.y, 0.6f);
        EXPECT_EQ(m_prints.size(), 1u);

        // Flat on the ground, with its roof up.
        const glm::mat4 turret =
            World::CalculateTransform(m_registry, wreck, 1.0f) *
            CalculateNodeTransform(*rig.shape, m_registry.get<World::Pose>(wreck).nodeTransforms, rig.turret);
        EXPECT_GT(turret[1].y, 0.98f);
        EXPECT_NEAR(FindPlace(wreck, rig.hull).x, 0.0f, 0.01f);
    }

    TEST_F(TankDamageTests, SideThatWasHitIsLiftedUntilTheTankLiesOnItsRoof)
    {
        const entt::entity wreck = Wreck(WreckKind::TurnedOver);
        Wait(0.3f);
        EXPECT_GT(m_registry.get<World::Stance>(wreck).lean.roll, 0.1f); // The right side is up

        Wait(4.0f);
        const TankRig& rig = m_registry.get<TankRig>(wreck);
        EXPECT_GT(m_registry.get<World::Stance>(wreck).lean.roll, glm::radians(140.0f));
        EXPECT_LT(FindPlace(wreck, rig.turret).y, FindPlace(wreck, rig.hull).y);
        EXPECT_LT(m_registry.get<World::Placement>(wreck).position.x, -0.5f);
    }

    TEST_F(TankDamageTests, TankTurnsOverFastestAtFirst)
    {
        const entt::entity wreck = Wreck(WreckKind::TurnedOver);
        Wait(0.2f);
        const float early = m_registry.get<World::Stance>(wreck).lean.roll;
        Wait(0.4f);
        const float middle = m_registry.get<World::Stance>(wreck).lean.roll;
        Wait(0.2f);
        EXPECT_GT(early, m_registry.get<World::Stance>(wreck).lean.roll - middle);
    }

    TEST_F(TankDamageTests, BodyOfAWreckMovesWithIt)
    {
        const entt::entity wreck = Wreck(WreckKind::TurnedOver);
        Wait(2.0f);

        const glm::vec3 place = m_registry.get<World::Placement>(wreck).position;
        EXPECT_LT(place.x, -0.5f);
        EXPECT_LT(glm::distance(m_physics.GetState(m_registry.get<Physics::BodyHandle>(wreck)).position, place), 0.01f);
        EXPECT_LT(glm::distance(m_registry.get<DrivingObstacle>(wreck).shapes.front().middle, glm::vec2(place.x, place.z)),
                  0.01f);
    }

    TEST_F(TankDamageTests, FlamesOfAWreckComeOutOfTornMetal)
    {
        const entt::entity wreck = Wreck(WreckKind::TurnedOver);
        EXPECT_EQ(m_registry.get<World::HitMarks>(wreck).marks.size(), m_registry.get<Burning>(wreck).fires.size());
    }

    TEST_F(TankDamageTests, BrokenTrackStaysBehindWhileTheTankRollsOn)
    {
        m_registry.get<TankDrive>(m_tank).speed = 4.0f;
        const entt::entity wreck = Wreck(WreckKind::BrokenTrack);
        Wait(3.0f);

        EXPECT_LT(m_registry.get<World::Placement>(wreck).position.z, -1.5f);
        const TankRig& rig = m_registry.get<TankRig>(wreck);
        float rearEnd = 0.0f;
        for (const std::size_t link : rig.tracks[RightSide].links)
        {
            EXPECT_NEAR(FindPlace(wreck, link).y, 0.05f, 0.06f);
            rearEnd = std::max(rearEnd, FindPlace(wreck, link).z);
        }
        EXPECT_GT(rearEnd, 3.0f);
    }

    TEST_F(TankDamageTests, EndsFitToWhatHasHappened)
    {
        const auto contains = [&](const glm::vec3& direction, std::optional<WreckKind> last, WreckKind kind)
        { return std::ranges::contains(FindWreckKinds(m_registry, m_tank, direction, last), kind); };
        constexpr glm::vec3 FromTheSide(-1.0f, 0.0f, 0.0f);
        constexpr glm::vec3 FromTheFront(0.0f, 0.0f, 1.0f);

        EXPECT_TRUE(contains(FromTheSide, std::nullopt, WreckKind::TurnedOver));
        EXPECT_FALSE(contains(FromTheFront, std::nullopt, WreckKind::TurnedOver));
        EXPECT_FALSE(contains(FromTheSide, std::nullopt, WreckKind::BrokenTrack));
        EXPECT_FALSE(contains(FromTheSide, WreckKind::LostTurret, WreckKind::LostTurret));

        m_registry.get<TankDrive>(m_tank).speed = 4.0f;
        EXPECT_TRUE(contains(FromTheFront, std::nullopt, WreckKind::BrokenTrack));
    }

    TEST(FiresTests, GasKeepsItsWayWhileItRises)
    {
        constexpr float Tick = 1.0f / 60.0f;

        Fire fire{.height = 3.0f, .tickLength = Tick};
        for (int index = 0; index < 80; ++index)
            fire.gas.push_back(Fire::Gas{.place = glm::vec2(index < 40 ? 1.0f : 0.0f, 0.0f)});

        // What has started earlier is higher now and still lies to the side, the newer gas below it does not.
        const auto spine = CalculateSpine(fire, glm::vec3(0.0f), 3.0f, 1.0f);
        EXPECT_FLOAT_EQ(spine.front().x, 0.0f);
        EXPECT_FLOAT_EQ(spine[2].x, 0.0f);
        EXPECT_FLOAT_EQ(spine.back().x, 1.0f);
    }

    TEST(FiresTests, FlameBecomesWeakAndGoesOut)
    {
        const Fire fire{.strongTime = 10.0f, .weakTime = 10.0f};
        EXPECT_FLOAT_EQ(CalculateFireStrength(fire, 0.0f), 0.0f);
        EXPECT_FLOAT_EQ(CalculateFireStrength(fire, 5.0f), 1.0f);
        EXPECT_NEAR(CalculateFireStrength(fire, 14.0f), 0.5f, 0.01f);
        EXPECT_FLOAT_EQ(CalculateFireStrength(fire, 20.0f), 0.0f);
    }

    TEST_F(TankDamageTests, FireAndSmokeOfAWreckAreShort)
    {
        for (const Fire& fire : m_registry.get<Burning>(Wreck(WreckKind::BurntOut)).fires)
        {
            EXPECT_NEAR(fire.delay + fire.strongTime + fire.weakTime, 3.0f, 0.01f);
            EXPECT_LT(fire.smokeTime, 2.0f);
        }
    }

    TEST_F(TankDamageTests, WreckIsPushedAwaySlowly)
    {
        const entt::entity wreck = Wreck(WreckKind::BurntOut);
        const entt::entity pusher = AddPusher(6.0f);
        Push(4.0f);

        const World::Placement& placement = m_registry.get<World::Placement>(wreck);
        EXPECT_LT(placement.position.z, -5.0f);
        EXPECT_GT(placement.position.z, -18.0f);
        const float speed =
            m_registry.get<World::PreviousPlacement>(pusher).position.z - m_registry.get<World::Placement>(pusher).position.z;
        const float share = speed / Tick / m_registry.get<TankDrive>(pusher).handling.maxSpeed;
        EXPECT_GT(share, 0.30f);
        EXPECT_LT(share, 0.55f);
        EXPECT_FALSE(m_prints.empty());
        EXPECT_FALSE(m_registry.get<TankWreck>(wreck).isSinking);

        // It stays where nobody pushes it any more, and the others know where.
        m_registry.get<TankDrive>(pusher).moveDirection = glm::vec2(0.0f);
        Push(0.5f);
        const float place = placement.position.z;
        Push(0.5f);
        EXPECT_NEAR(placement.position.z, place, 0.01f);
        const DrivingObstacle& obstacle = m_registry.get<DrivingObstacle>(wreck);
        ASSERT_FALSE(obstacle.movedShapes.empty());
        EXPECT_NEAR(obstacle.movedShapes.front().middle.y, place, 0.5f);
    }

    TEST_F(TankDamageTests, WreckThatIsHeldSinksAndDisappears)
    {
        m_physics.AddObstacle({.position = glm::vec3(0.0f, 0.0f, -4.0f), .size = glm::vec2(8.0f, 1.0f)});
        const entt::entity wreck = Wreck(WreckKind::LostTurret);
        const entt::entity pusher = AddPusher(6.0f);
        for (int tick = 0; tick < 600 && !m_registry.get<TankWreck>(wreck).isSinking; ++tick)
            Push(Tick);
        ASSERT_TRUE(m_registry.get<TankWreck>(wreck).isSinking);

        // As long as it is to be seen, nobody drives into it.
        const float place = m_registry.get<World::Placement>(pusher).position.z;
        Push(0.8f);
        EXPECT_LT(m_registry.get<World::Stance>(wreck).lean.height, -0.3f);
        EXPECT_NEAR(m_registry.get<World::Placement>(pusher).position.z, place, 0.05f);

        Push(3.0f);
        EXPECT_FALSE(m_registry.valid(wreck));
        EXPECT_LT(m_registry.get<World::Placement>(pusher).position.z, 0.0f);
    }

    TEST_F(TankDamageTests, WreckThatNobodyPushesStays)
    {
        m_physics.AddObstacle({.position = glm::vec3(0.0f, 0.0f, -4.0f), .size = glm::vec2(8.0f, 1.0f)});
        const entt::entity wreck = Wreck(WreckKind::BurntOut);
        AddPusher(6.0f);
        Push(1.5f);
        m_registry.view<TankDrive>().each([](TankDrive& drive) { drive.moveDirection = glm::vec2(0.0f); });
        Push(5.0f);
        EXPECT_FALSE(m_registry.get<TankWreck>(wreck).isSinking);
    }

    TEST_F(TankDamageTests, NothingOfAWreckIsLeftAfterANewStart)
    {
        DrivingMap map{std::vector<glm::vec2>{{-20.0f, -20.0f}, {20.0f, -20.0f}, {20.0f, 20.0f}, {-20.0f, 20.0f}}, {}};
        const entt::entity wreck = Wreck(WreckKind::BurntOut);
        UpdateDrivingMap(m_registry, map);
        const glm::ivec2 cell = map.FindCell(glm::vec2(0.0f));
        EXPECT_TRUE(map.IsBlockedBy(Hindrance::Wreck, cell));
        EXPECT_FALSE(map.IsClosed(cell));

        RemoveWrecks(m_registry, m_physics, map);
        EXPECT_FALSE(m_registry.valid(wreck));
        EXPECT_FALSE(map.IsBlockedBy(Hindrance::Wreck, cell));
        EXPECT_FALSE(m_physics.FindHit(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(-10.0f, 0.0f, 0.0f), m_playerBody).has_value());
    }
}
