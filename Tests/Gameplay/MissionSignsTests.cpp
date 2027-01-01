#include "Gameplay/Breakables.h"
#include "Gameplay/MissionSigns.h"
#include "Gameplay/Player.h"
#include "Gameplay/Props.h"
#include "Gameplay/TankRig.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        using Kind = Renderer::Beacon::Kind;

        constexpr float TickTime = 1.0f / 60.0f;
        constexpr glm::vec2 Camp(0.0f, -50.0f);

        Renderer::ModelData LoadCrate()
        {
            const auto model =
                Renderer::LoadModel(std::filesystem::path(ASSETS_DIRECTORY) / "Models" /
                                    std::format("{}.glb", PropNames[std::to_underlying(PropKind::SupplyCrate)]));
            if (!model.has_value())
                throw std::runtime_error(model.error());

            return *model;
        }

        // A player, a place to reach and perhaps a crate there.
        class Battle
        {
        public:
            explicit Battle(bool hasCrate)
            {
                registry.emplace<Player>(player);
                registry.emplace<World::Placement>(player);
                registry.emplace<TankRig>(player, TankRig{.hullSize = glm::vec2(2.4f, 3.8f)});
                if (hasCrate)
                {
                    PropModels models;
                    models.breakableParts[std::to_underlying(PropKind::SupplyCrate)] = FindBreakableParts(crateModel);
                    const std::array places{PropPlace{
                        .kind = PropKind::SupplyCrate, .x = Camp.x, .z = Camp.y, .headingInDegrees = 30.0f, .scale = 1.5f}};
                    crate = AddProps(registry, physics, models, places, ground).front();
                }
                signs.emplace(missions, registry, ground);
            }

            // The beacons after that time.
            const std::vector<Renderer::Beacon>& Wait(float seconds)
            {
                for (float time = 0.0f; time < seconds; time += TickTime)
                    signs->Update(states, registry, physics, TickTime, random, glows);
                PoseBreakables(registry, 1.0f);
                signs->Pose(registry, 1.0f);
                signs->Collect(registry, 1.0f, scene);

                return scene.beacons;
            }

            int CountBeacons(Kind kind) const
            {
                return static_cast<int>(std::ranges::count(scene.beacons, kind, &Renderer::Beacon::kind));
            }

            const Renderer::ModelData crateModel = LoadCrate();
            const std::vector<Mission> missions{{.kind = MissionKind::ReachPlace, .title = "Place", .place = Camp}};
            std::vector<MissionState> states{{.title = "Place", .isReachable = true}};
            entt::registry registry;
            Physics::PhysicsWorld physics;
            World::GroundMap ground{glm::vec2(8.0f)};
            entt::entity player = registry.create();
            entt::entity crate = entt::null;
            std::optional<MissionSigns> signs;
            Core::RandomGenerator random;
            FlyingGlows glows;
            Renderer::Scene scene;
        };
    }

    TEST(MissionSignsTests, CircleWaitsForItsTurn)
    {
        Battle battle(false);
        battle.states[0].isReachable = false;
        EXPECT_TRUE(battle.Wait(TickTime).empty());

        battle.states[0].isReachable = true;
        ASSERT_FALSE(battle.Wait(TickTime).empty());
        EXPECT_EQ(battle.scene.beacons[0].kind, Kind::Ring);
        EXPECT_EQ(battle.scene.beacons[0].radius, battle.missions[0].radius);
        EXPECT_EQ(battle.CountBeacons(Kind::Wall), 0);
    }

    TEST(MissionSignsTests, ColumnOfLightStandsOnlyForAMoment)
    {
        Battle battle(false);
        battle.states[0].result = MissionResult::Done;
        battle.Wait(0.3f);
        EXPECT_GT(battle.CountBeacons(Kind::Wall), 0);
        EXPECT_GT(battle.glows.GetCount(), 0u);

        EXPECT_TRUE(battle.Wait(2.0f).empty());
    }

    TEST(MissionSignsTests, OutlineGoesAroundTheCrate)
    {
        Battle battle(true);
        ASSERT_EQ(battle.Wait(TickTime).size(), 1u);
        const Renderer::Beacon& outline = battle.scene.beacons[0];
        ASSERT_EQ(outline.kind, Kind::Outline);

        // How far the crate reaches along each axis of the outline, as a part of its half axis.
        const World::Placement& placement = battle.registry.get<World::Placement>(battle.crate);
        const float sine = std::sin(placement.heading);
        const float cosine = std::cos(placement.heading);
        const Renderer::ModelNode& node = battle.crateModel.nodes[battle.registry.get<SupplyCrate>(battle.crate).node];
        ASSERT_EQ(node.name, "Supply");
        glm::vec3 reach(0.0f);
        for (const Renderer::Vertex& vertex : battle.crateModel.meshes[*node.mesh].vertices)
        {
            const glm::vec3 point = glm::vec3(node.transform * glm::vec4(vertex.position, 1.0f)) * placement.scale;
            const glm::vec3 turned(cosine * point.x + sine * point.z, point.y, cosine * point.z - sine * point.x);
            const glm::vec3 way = placement.position + turned - outline.position;
            for (int axis = 0; axis < 3; ++axis)
            {
                const glm::vec3 halfAxis(outline.halfAxes[static_cast<std::size_t>(axis)]);
                reach[axis] = std::max(reach[axis], std::abs(glm::dot(way, halfAxis)) / glm::dot(halfAxis, halfAxis));
            }
        }
        for (int axis = 0; axis < 3; ++axis)
            EXPECT_NEAR(reach[axis], 1.0f, 0.06f) << axis;
    }

    TEST(MissionSignsTests, CrateFliesIntoTheTankAndComesBackWithANewStart)
    {
        Battle battle(true);
        battle.Wait(TickTime);
        const glm::vec3 start = battle.scene.beacons[0].position;

        const glm::vec3 tankPosition(Camp.x + 6.0f, 0.0f, Camp.y);
        battle.registry.get<World::Placement>(battle.player).position = tankPosition;
        battle.states[0].result = MissionResult::Done;
        battle.Wait(0.3f);
        ASSERT_EQ(battle.scene.beacons.size(), 1u);
        const glm::vec3 middle = battle.scene.beacons[0].position;
        EXPECT_GT(middle.y, start.y + 1.5f);
        EXPECT_LT(glm::distance(middle, tankPosition), glm::distance(start, tankPosition));

        // Only the light of the tank is left, and the crate is under the ground.
        battle.Wait(0.4f);
        ASSERT_EQ(battle.scene.beacons.size(), 1u);
        EXPECT_LT(glm::distance(battle.scene.beacons[0].position, tankPosition), 2.0f);
        const World::Pose& pose = battle.registry.get<World::Pose>(battle.crate);
        EXPECT_LT(pose.nodeTransforms[battle.registry.get<SupplyCrate>(battle.crate).node][3].y, -5.0f);
        EXPECT_TRUE(battle.Wait(3.0f).empty());

        ResetBreakables(battle.registry, battle.physics);
        battle.signs->Reset(battle.registry, battle.physics);
        battle.states[0].result = MissionResult::Open;
        ASSERT_EQ(battle.Wait(TickTime).size(), 1u);
        EXPECT_LT(glm::distance(battle.scene.beacons[0].position, start), 0.001f);
    }
}
