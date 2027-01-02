#include "Editor/MissionChanges.h"
#include "Gameplay/Props.h"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;
    using Gameplay::Mission;
    using Gameplay::MissionType;

    TEST(MissionChangesTests, TypeKeepsOnlyWhatItNeeds)
    {
        Mission mission{.text = "Win", .isAdditional = true, .isHidden = true};

        SetMissionType(mission, MissionType::ReachPlace, {3.001f, -4.0f});
        EXPECT_EQ(mission.type, MissionType::ReachPlace);
        EXPECT_EQ(mission.text, "Win");
        EXPECT_TRUE(mission.isAdditional);
        EXPECT_TRUE(mission.isHidden);
        EXPECT_EQ(mission.place, glm::vec2(3.0f, -4.0f));

        mission.radius = 9.0f;
        SetMissionType(mission, MissionType::ReachPlace, {50.0f, 50.0f}); // It is one already
        EXPECT_EQ(mission.place, glm::vec2(3.0f, -4.0f));
        EXPECT_FLOAT_EQ(mission.radius, 9.0f);

        SetMissionType(mission, MissionType::DestroyTargets, {50.0f, 50.0f});
        EXPECT_EQ(mission.place, glm::vec2(0.0f));
    }

    TEST(MissionChangesTests, MainAndAdditionalMissionsHaveTheirOwnOrder)
    {
        const std::vector<Mission> missions{
            {.text = "1"}, {.text = "a", .isAdditional = true}, {.text = "2"}, {.text = "b", .isAdditional = true}};

        EXPECT_EQ(FindNextMission(missions, 0, MissionDirection::Down), 2u);
        EXPECT_EQ(FindNextMission(missions, 2, MissionDirection::Up), 0u);
        EXPECT_EQ(FindNextMission(missions, 3, MissionDirection::Up), 1u);
        EXPECT_EQ(FindNextMission(missions, 0, MissionDirection::Up), std::nullopt);
        EXPECT_EQ(FindNextMission(missions, 1, MissionDirection::Up), std::nullopt);
        EXPECT_EQ(FindNextMission(missions, 2, MissionDirection::Down), std::nullopt);
        EXPECT_EQ(FindNextMission(missions, 3, MissionDirection::Down), std::nullopt);
    }

    TEST(MissionChangesTests, TargetsAreChosenByTheirIDs)
    {
        Level level;
        level.enemies.resize(3);
        level.missions = {{.type = MissionType::DestroyTargets, .targets = std::vector<int>()},
                          {.type = MissionType::DestroyTargets}};

        ToggleTarget(level, 0, 2);
        ToggleTarget(level, 0, 0);
        EXPECT_EQ(level.missions[0].targets, (std::vector{1, 2}));
        EXPECT_TRUE(IsTarget(level.missions[0], level.enemies[0]));
        EXPECT_FALSE(IsTarget(level.missions[0], level.enemies[1]));
        EXPECT_TRUE(IsTarget(level.missions[1], level.enemies[1])); // It means all of them

        ToggleTarget(level, 0, 2);
        EXPECT_EQ(level.missions[0].targets, std::vector{2});
        EXPECT_FALSE(level.enemies[2].id.has_value()); // Nobody needs it any more

        level.enemies.erase(level.enemies.begin());
        TidyTargets(level);
        EXPECT_EQ(level.missions[0].targets, std::vector<int>());
    }

    TEST(MissionChangesTests, FindsTheNearestSupplyCrate)
    {
        Level level;
        level.props = {{.kind = Gameplay::PropKind::Barrel, .x = 0.0f},
                       {.kind = Gameplay::PropKind::SupplyCrate, .x = 3.0f},
                       {.kind = Gameplay::PropKind::SupplyCrate, .x = 2.0f}};

        EXPECT_EQ(FindSupplyCrate(level, {0.0f, 0.0f}, 5.0f), glm::vec2(2.0f, 0.0f));
        EXPECT_FALSE(FindSupplyCrate(level, {0.0f, 0.0f}, 1.0f).has_value());
    }
}
