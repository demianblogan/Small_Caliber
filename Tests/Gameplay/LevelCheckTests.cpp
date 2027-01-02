#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelCheck.h"
#include "Gameplay/LevelFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // A square of 60 x 60 m with the player at the bottom and an enemy at the top.
        Level CreateGoodLevel()
        {
            Level level;
            level.border = {BorderCorner{{-30.0f, -30.0f}}, BorderCorner{{30.0f, -30.0f}}, BorderCorner{{30.0f, 30.0f}},
                            BorderCorner{{-30.0f, 30.0f}}};
            level.playerPlace = glm::vec2(0.0f, 20.0f);
            level.enemies = {EnemyPlace{.place = {0.0f, -20.0f}}};

            return level;
        }

        // All messages in one text.
        std::string Check(const Level& level)
        {
            std::string text;
            for (const LevelProblem& problem : CheckLevel(level))
                text += problem.message + '\n';

            return text;
        }

        bool Contains(const std::string& text, std::string_view part)
        {
            return text.find(part) != std::string::npos;
        }

        Stream CreateRiver()
        {
            return Stream{.kind = StreamKind::River, .points = {{-40.0f, 0.0f}, {0.0f, 0.0f}, {40.0f, 0.0f}}, .width = 7.0f};
        }
    }

    TEST(LevelCheckTests, MissionsHaveToBePossible)
    {
        Level level = CreateGoodLevel();
        level.texts = {{"All", "Destroy all"}, {"Camp", "Reach the camp"}};
        level.missions = {{.type = MissionType::DestroyTargets, .text = "All", .targets = std::vector<int>()},
                          {.type = MissionType::ReachPlace, .text = "Camp", .place = {100.0f, 0.0f}}};
        const std::string text = Check(level);
        EXPECT_TRUE(Contains(text, "main mission 1 has no targets")) << text;
        EXPECT_TRUE(Contains(text, "main mission 2 has a place that the player cannot reach")) << text;

        level.missions = {{.type = MissionType::ReachPlace, .text = "Camp", .isAdditional = true, .place = {5.0f, 0.0f}}};
        EXPECT_EQ(Check(level), "There is no main mission, so nobody can win\n");
    }

    TEST(LevelCheckTests, MissionsHaveToBeFinished)
    {
        Level level = CreateGoodLevel();
        level.texts = {{"All", "Destroy all"}};
        level.missions = {{.type = MissionType::DestroyTargets, .text = "All"}};
        EXPECT_EQ(Check(level), "");

        level.missions = {{.text = "All"},
                          {.type = MissionType::DestroyTargets, .isAdditional = true},
                          {.type = MissionType::ReachPlace, .text = "Camp"}};
        const std::string text = Check(level);
        EXPECT_TRUE(Contains(text, "main mission 1 has no type")) << text;
        EXPECT_TRUE(Contains(text, "additional mission 1 has no text")) << text;
        EXPECT_TRUE(Contains(text, "main mission 2 has the text \"Camp\"")) << text;
    }

    TEST(LevelCheckTests, NothingIsWrongWithAGoodLevel)
    {
        EXPECT_EQ(Check(CreateGoodLevel()), "");
    }

    TEST(LevelCheckTests, StartHasToBeFree)
    {
        Level level = CreateGoodLevel();
        level.props = {PropPlace{.kind = PropKind::Boulder, .x = 3.0f, .z = 20.0f}};
        EXPECT_TRUE(Contains(Check(level), "The player starts too near to the Boulder at [3, 20]"));

        level = CreateGoodLevel();
        level.enemies.front().place = glm::vec2(0.0f, -40.0f);
        EXPECT_TRUE(Contains(Check(level), "The enemy at [0, -40] starts outside"));

        level.enemies.front().place = glm::vec2(2.0f, 20.0f);
        EXPECT_TRUE(Contains(Check(level), "another tank"));
    }

    TEST(LevelCheckTests, ProblemKnowsItsPlace)
    {
        Level level = CreateGoodLevel();
        level.enemies.front().place = glm::vec2(0.0f, -40.0f);

        const std::vector<LevelProblem> problems = CheckLevel(level);

        ASSERT_FALSE(problems.empty());
        EXPECT_EQ(problems.front().place, glm::vec2(0.0f, -40.0f));
    }

    TEST(LevelCheckTests, RiverNeedsABridge)
    {
        Level level = CreateGoodLevel();
        level.streams = {CreateRiver()};
        EXPECT_TRUE(Contains(Check(level), "The enemy at [0, -20] cannot be reached"));

        level.props = {PropPlace{.kind = PropKind::WoodenBridge, .headingInDegrees = 90.0f}};
        EXPECT_EQ(Check(level), "");

        level.props.clear();
        level.streams.front().kind = StreamKind::Brook;
        EXPECT_EQ(Check(level), "");
    }

    TEST(LevelCheckTests, OnlySmallTreesLetATankThrough)
    {
        Level level = CreateGoodLevel();
        for (float x = -29.0f; x < 30.0f; x += 2.0f)
            level.plants.push_back(PlantPlace{.kind = PlantKind::Oak, .x = x});
        EXPECT_TRUE(Contains(Check(level), "cannot be reached"));

        for (PlantPlace& plant : level.plants)
            plant.kind = PlantKind::Birch;
        EXPECT_EQ(Check(level), "");
    }

    TEST(LevelCheckTests, PointsOfRoutesHaveToBeReached)
    {
        Level level = CreateGoodLevel();
        level.enemies.front().order = EnemyOrder::Patrol;
        level.enemies.front().route = {{10.0f, -20.0f}, {10.0f, 10.0f}};
        EXPECT_EQ(Check(level), "");

        level.props = {PropPlace{.kind = PropKind::Boulder, .x = 10.0f, .z = 10.0f}};
        EXPECT_TRUE(Contains(Check(level), "The enemy at [0, -20] cannot drive to the point [10, 10] of its route"));

        // The player can shoot a way through sandbags, the enemy does not.
        level.props.clear();
        for (float x = -30.0f; x <= 30.0f; x += 1.0f)
            level.props.push_back(PropPlace{.kind = PropKind::SandbagWall, .x = x, .z = 0.0f});
        const std::string problems = Check(level);
        EXPECT_TRUE(Contains(problems, "to the point [10, 10]"));
        EXPECT_FALSE(Contains(problems, "to the point [10, -20]"));
        EXPECT_FALSE(Contains(problems, "cannot be reached by the player"));
    }

    TEST(LevelCheckTests, OnlyRocksAndBridgesStandInWater)
    {
        Level level = CreateGoodLevel();
        level.streams = {CreateRiver()};
        level.props = {PropPlace{.kind = PropKind::WoodenBridge, .headingInDegrees = 90.0f},
                       PropPlace{.kind = PropKind::Boulder, .x = 12.0f}};
        EXPECT_EQ(Check(level), "");

        level.props.push_back(PropPlace{.kind = PropKind::Crate, .x = 20.0f});
        level.plants.push_back(PlantPlace{.kind = PlantKind::Hazel, .x = -20.0f});
        const std::string problems = Check(level);
        EXPECT_TRUE(Contains(problems, "The Crate at [20, 0] stands in the water"));
        EXPECT_TRUE(Contains(problems, "The Hazel at [-20, 0] stands in the water"));
    }

    TEST(LevelCheckTests, SideWithoutTapeHasToBeClosed)
    {
        Level level = CreateGoodLevel();
        level.border[0].hasTape = false; // The upper side
        EXPECT_TRUE(Contains(Check(level), "The side of the border from [-30, -30] to [30, -30] has no tape"));

        level.streams = {CreateRiver()};
        for (glm::vec2& point : level.streams.front().points)
            point.y = -28.0f;
        EXPECT_EQ(Check(level), "");
    }

    TEST(LevelCheckTests, NothingIsWrongWithTheLevelsOfTheGame)
    {
        const std::filesystem::path directory = std::filesystem::path(ASSETS_DIRECTORY) / "Levels";
        const auto catalog = LoadLevelCatalog(directory);
        ASSERT_TRUE(catalog.has_value()) << catalog.error();

        std::vector<std::string> names = catalog->campaign;
        names.append_range(catalog->otherLevels);
        for (const std::string& name : names)
        {
            const auto level = LoadLevel(GetLevelPath(directory, name));
            ASSERT_TRUE(level.has_value()) << level.error();
            EXPECT_EQ(Check(*level), "") << name;
        }
    }
}
