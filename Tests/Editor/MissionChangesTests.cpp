#include "Editor/MissionChanges.h"

#include <gtest/gtest.h>

#include <optional>
#include <vector>

namespace SmallCaliber::Editor
{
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
}
