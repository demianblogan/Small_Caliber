#include "Gameplay/Level.h"
#include "Gameplay/TankRig.h"

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // Uses the tank of the game.
    class TankRigTests : public testing::Test
    {
    protected:
        void SetUp() override
        {
            const auto model = Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" / "PlayerTank.glb");
            ASSERT_TRUE(model.has_value()) << model.error();

            auto rig = CreateTankRig(*model);
            ASSERT_TRUE(rig.has_value()) << rig.error();
            m_rig = std::move(*rig);
        }

        [[nodiscard]] std::vector<glm::mat4> Pose(float left, float right, float turretTurn = 0.0f, const HullTilt& tilt = {},
                                                  float barrelShift = 0.0f) const
        {
            std::vector<glm::mat4> transforms;
            PoseTank(m_rig, {left, right}, turretTurn, tilt, barrelShift, transforms);

            return transforms;
        }

        // The link that lies on the ground in the middle of the tank.
        [[nodiscard]] std::size_t FindLinkOnTheGround(std::size_t side) const
        {
            const auto distanceToGround = [this](std::size_t link)
            {
                const glm::vec3 position(m_rig.restTransforms[link][3]);

                return glm::length(glm::vec2(position.y, position.z));
            };

            return *std::ranges::min_element(m_rig.tracks[side].links, {}, distanceToGround);
        }

        TankRig m_rig;
    };

    TEST_F(TankRigTests, AllMovingPartsAreFound)
    {
        EXPECT_EQ(m_rig.wheels.size(), 14);
        EXPECT_GT(m_rig.tracks[LeftSide].links.size(), 50);
        EXPECT_EQ(m_rig.tracks[LeftSide].links.size(), m_rig.tracks[RightSide].links.size());
        EXPECT_NEAR(m_rig.tracks[LeftSide].linkLength, 0.13f, 0.01f);
    }

    TEST_F(TankRigTests, TracksLieOnTheGroundAtBothSides)
    {
        const TankRig::Contact& left = m_rig.tracks[LeftSide].contact;
        const TankRig::Contact& right = m_rig.tracks[RightSide].contact;
        EXPECT_NEAR(left.middle.x, -1.0f, 0.01f);
        EXPECT_NEAR(right.middle.x, 1.0f, 0.01f);
        EXPECT_NEAR(left.size.x, 0.36f, 0.01f);
        EXPECT_GT(left.size.y, 2.0f);
        EXPECT_LT(left.size.y, m_rig.hullSize.y);

        // It rises at both ends, so the whole track is longer.
        EXPECT_LT(m_rig.tracks[LeftSide].front, left.middle.y - left.size.y * 0.5f);
        EXPECT_GT(m_rig.tracks[LeftSide].rear, left.middle.y + left.size.y * 0.5f);
    }

    TEST_F(TankRigTests, NothingMovesWithoutAWay)
    {
        const std::vector<glm::mat4> transforms = Pose(0.0f, 0.0f);

        ASSERT_EQ(transforms.size(), m_rig.restTransforms.size());
        for (std::size_t node = 0; node < transforms.size(); ++node)
            for (int column = 0; column < 4; ++column)
                EXPECT_NEAR(glm::distance(transforms[node][column], m_rig.restTransforms[node][column]), 0.0f, 1e-4f) << node;
    }

    TEST_F(TankRigTests, LinksOnTheGroundStayWhereTheyAre)
    {
        // The tank drives 0.2 m to -Z, so on the hull a link on the ground goes 0.2 m to +Z.
        constexpr float Way = 0.2f;
        const std::size_t link = FindLinkOnTheGround(RightSide);
        const glm::vec3 before(m_rig.restTransforms[link][3]);
        const glm::vec3 after(Pose(0.0f, Way)[link][3]);

        EXPECT_NEAR(after.x, before.x, 1e-4f);
        EXPECT_NEAR(after.y, before.y, 1e-3f);
        EXPECT_NEAR(after.z, before.z + Way, 1e-3f);
    }

    TEST_F(TankRigTests, SidesMoveByThemselves)
    {
        const std::vector<glm::mat4> transforms = Pose(0.2f, 0.0f);
        const std::size_t left = FindLinkOnTheGround(LeftSide);
        const std::size_t right = FindLinkOnTheGround(RightSide);

        EXPECT_GT(transforms[left][3].z, m_rig.restTransforms[left][3].z + 0.1f);
        EXPECT_NEAR(transforms[right][3].z, m_rig.restTransforms[right][3].z, 1e-4f);
    }

    TEST_F(TankRigTests, TrackIsAClosedCircle)
    {
        const TankRig::Track& track = m_rig.tracks[LeftSide];
        const float length = track.linkLength * static_cast<float>(track.places.size());
        const std::size_t link = track.links.front();

        // After a full circle, forward or backwards, every link is where it was.
        for (const float way : {length, -length, length * 100.0f})
        {
            const glm::vec3 position(Pose(way, 0.0f)[link][3]);
            EXPECT_NEAR(glm::distance(position, glm::vec3(m_rig.restTransforms[link][3])), 0.0f, 0.01f) << way;
        }
    }

    TEST_F(TankRigTests, WheelsRollOnTheirPlaces)
    {
        const TankRig::Wheel& wheel = m_rig.wheels.front();
        const float quarter = wheel.radius * glm::radians(90.0f);
        std::array<float, SideCount> distances{};
        distances[wheel.side] = quarter;
        const glm::mat4 transform = Pose(distances[LeftSide], distances[RightSide])[wheel.node];

        // The top of the wheel has moved to the front, which is -Z. The axle has not moved.
        EXPECT_NEAR(glm::distance(glm::vec3(transform[1]), glm::vec3(0.0f, 0.0f, -1.0f)), 0.0f, 1e-4f);
        EXPECT_EQ(transform[3], m_rig.restTransforms[wheel.node][3]);
    }

    TEST_F(TankRigTests, TurretTurnsOnItsAxis)
    {
        const std::vector<glm::mat4> transforms = Pose(0.0f, 0.0f, glm::radians(90.0f));

        // The front has gone from -Z to the left, the turret has not moved.
        EXPECT_NEAR(glm::distance(glm::vec3(transforms[m_rig.turret] * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)),
                                  glm::vec3(-1.0f, 0.0f, 0.0f)),
                    0.0f, 1e-4f);
        EXPECT_EQ(transforms[m_rig.turret][3], m_rig.restTransforms[m_rig.turret][3]);
    }

    TEST_F(TankRigTests, HullAndTurretLeanAboveTheTracks)
    {
        const std::vector<glm::mat4> transforms = Pose(0.0f, 0.0f, 0.0f, HullTilt{.pitch = 0.1f, .roll = 0.05f});

        // The front, which is -Z, and the right side go up.
        for (const std::size_t node : {m_rig.hull, m_rig.turret})
        {
            EXPECT_GT((transforms[node] * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f)).y, 0.05f);
            EXPECT_GT((transforms[node] * glm::vec4(1.0f, 0.0f, 0.0f, 0.0f)).y, 0.02f);
        }

        const std::size_t wheel = m_rig.wheels.front().node;
        const std::size_t link = m_rig.tracks[LeftSide].links.front();
        EXPECT_EQ(transforms[wheel], m_rig.restTransforms[wheel]);
        EXPECT_EQ(transforms[link][3], Pose(0.0f, 0.0f)[link][3]);
    }

    TEST_F(TankRigTests, SizeOfTheHullIsFound)
    {
        EXPECT_NEAR(m_rig.hullSize.x, 2.42f, 0.01f);
        EXPECT_NEAR(m_rig.hullSize.y, 4.21f, 0.02f);
    }

    TEST_F(TankRigTests, BarrelSlidesBackInTheTurret)
    {
        const std::vector<glm::mat4> rest = Pose(0.0f, 0.0f);
        const std::vector<glm::mat4> shifted = Pose(0.0f, 0.0f, 0.0f, {}, 0.3f);

        EXPECT_NEAR(shifted[m_rig.barrel][3].z - rest[m_rig.barrel][3].z, 0.3f, 1e-5f); // Forward is -Z
        EXPECT_EQ(shifted[m_rig.turret], rest[m_rig.turret]);
    }

    TEST_F(TankRigTests, EndOfTheBarrelIsFound)
    {
        EXPECT_NEAR(m_rig.muzzleHeight, 1.46f, 0.01f);
        EXPECT_NEAR(m_rig.muzzleDistance, 2.28f, 0.01f);
    }

    class EnemyRigTests : public testing::TestWithParam<std::string_view>
    {};

    TEST_P(EnemyRigTests, TankHasEverythingThatMoves)
    {
        const auto model =
            Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" / std::format("{}.glb", GetParam()));
        ASSERT_TRUE(model.has_value()) << model.error();
        const auto rig = CreateTankRig(*model);
        ASSERT_TRUE(rig.has_value()) << rig.error();

        EXPECT_GE(rig->wheels.size(), 12);
        EXPECT_NEAR(rig->tracks[LeftSide].linkLength, 0.13f, 0.01f);
        EXPECT_NEAR(rig->tracks[LeftSide].contact.middle.x, -rig->tracks[RightSide].contact.middle.x, 0.001f);
        EXPECT_GT(rig->muzzleDistance, rig->hullSize.y * 0.3f);
        EXPECT_GT(rig->muzzleHeight, 1.0f);
    }

    INSTANTIATE_TEST_SUITE_P(AllKinds, EnemyRigTests, testing::ValuesIn(EnemyNames),
                             [](const testing::TestParamInfo<std::string_view>& name) { return std::string(name.param); });

    TEST(TrackMovementTests, SpeedsFollowFromTheWayOfTheTracks)
    {
        // Counter-clockwise the right track runs farther.
        const TankTracks tracks{.distanceFromMiddle = 2.0f, .distances = {1.1f, 1.5f}, .previousDistances = {1.0f, 1.0f}};
        const TrackMovement movement = CalculateMovement(tracks, 0.1f);

        EXPECT_NEAR(movement.speeds[LeftSide], 1.0f, 0.001f);
        EXPECT_NEAR(movement.speeds[RightSide], 5.0f, 0.001f);
        EXPECT_NEAR(movement.speed, 3.0f, 0.001f);
        EXPECT_NEAR(movement.turnSpeed, 1.0f, 0.001f);
    }

    TEST_F(TankRigTests, ModelWithoutTracksIsRefused)
    {
        EXPECT_FALSE(CreateTankRig(Renderer::ModelData{}).has_value());
    }
}
