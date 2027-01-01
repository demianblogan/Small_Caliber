#include "Core/Files/TextFile.h"
#include "Gameplay/TankBalance.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <string>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr TankBalance ChangedBalance{
            .player = {.maxSpeed = 10.3f, .reverseSpeed = 4.0f, .acceleration = 9.7f, .braking = 30.0f},
            .enemies = {TankHandling{.maxSpeed = 5.5f}, TankHandling{.reloadTime = 2.5f}},
            .enemyRanges = {EnemyRanges{.sightRadius = 21.5f}, EnemyRanges{.shotRadius = 40.0f}},
        };
    }

    TEST(TankBalanceTests, WrittenBalanceIsReadUnchanged)
    {
        const auto balance = ParseTankBalance(ConvertToJSON(ChangedBalance));
        ASSERT_TRUE(balance.has_value());

        for (const HandlingProperty& property : HandlingProperties)
        {
            EXPECT_FLOAT_EQ(balance->player.*property.value, ChangedBalance.player.*property.value) << property.key;
            for (std::size_t kind = 0; kind < EnemyNames.size(); ++kind)
                EXPECT_FLOAT_EQ(balance->enemies[kind].*property.value, ChangedBalance.enemies[kind].*property.value)
                    << EnemyNames[kind] << ' ' << property.key;
        }
        for (const EnemyRangeProperty& property : EnemyRangeProperties)
            for (std::size_t kind = 0; kind < EnemyNames.size(); ++kind)
                EXPECT_FLOAT_EQ(balance->enemyRanges[kind].*property.value, ChangedBalance.enemyRanges[kind].*property.value)
                    << EnemyNames[kind] << ' ' << property.key;
    }

    TEST(TankBalanceTests, NumbersAreWrittenShortAndAnglesInDegrees)
    {
        const std::string text = ConvertToJSON(ChangedBalance);

        EXPECT_NE(text.find("\"max_speed\": 10.3,"), std::string::npos) << text;
        EXPECT_NE(text.find("\"turn_speed_degrees\": 160.0"), std::string::npos) << text;
    }

    TEST(TankBalanceTests, WrongValuesAreDefaultAndTheOthersAreKept)
    {
        const auto balance = ParseTankBalance(R"({"player": {
            "max_speed": -8,
            "reverse_speed": "fast",
            "acceleration": 1e300,
            "braking": 12
        }, "enemies": {"Scout": {"max_speed": 5}, "Grunt": 7}})");

        EXPECT_EQ(balance,
                  (TankBalance{.player = {.braking = 12.0f}, .enemies = {TankHandling{.maxSpeed = 5.0f}}, .enemyRanges = {}}));
        EXPECT_EQ(ParseTankBalance("{}"), TankBalance{});
    }

    TEST(TankBalanceTests, TextThatIsNotJSONIsReported)
    {
        EXPECT_FALSE(ParseTankBalance("").has_value());
        EXPECT_FALSE(ParseTankBalance("[1, 2]").has_value());
    }

    TEST(TankBalanceTests, FileOfTheGameIsComplete)
    {
        auto text = Core::ReadTextFile(std::filesystem::path(ASSETS_DIRECTORY) / "Balance" / "Tanks.json");
        ASSERT_TRUE(text.has_value()) << text.error();
        std::erase(*text, '\r'); // Git may have changed the ends of the lines

        // Written again, it is the same: nothing is missing, unknown or out of its range.
        const auto balance = ParseTankBalance(*text);
        ASSERT_TRUE(balance.has_value()) << balance.error();
        EXPECT_EQ(ConvertToJSON(*balance), *text);
    }

    // Uses a folder in the temporary folder of Windows and deletes it after the test.
    class TankBalanceFileTests : public testing::Test
    {
    protected:
        void TearDown() override
        {
            std::filesystem::remove_all(m_directory);
        }

        // Every test runs in its own process, several at a time, so each needs its own name.
        const std::filesystem::path m_directory =
            std::filesystem::temp_directory_path() /
            (std::string("SmallCaliber") + testing::UnitTest::GetInstance()->current_test_info()->name());
        const std::filesystem::path m_gamePath = m_directory / "Game" / "Tanks.json";
        const std::filesystem::path m_projectPath = m_directory / "Project" / "Tanks.json";
    };

    TEST_F(TankBalanceFileTests, IsSavedNextToTheGameAndInTheProject)
    {
        TankBalanceFile file(m_gamePath, m_projectPath);
        EXPECT_EQ(file.Load(), TankBalance{});

        ASSERT_TRUE(file.Save(ChangedBalance).has_value());
        EXPECT_EQ(file.GetSaved(), ChangedBalance);
        EXPECT_EQ(Core::ReadTextFile(m_gamePath), ConvertToJSON(ChangedBalance));
        EXPECT_EQ(Core::ReadTextFile(m_projectPath), ConvertToJSON(ChangedBalance));
    }

    TEST_F(TankBalanceFileTests, WithoutAProjectOnlyTheGameIsChanged)
    {
        TankBalanceFile file(m_gamePath, {});

        ASSERT_TRUE(file.Save(ChangedBalance).has_value());
        EXPECT_TRUE(std::filesystem::exists(m_gamePath));
        EXPECT_FALSE(std::filesystem::exists(m_projectPath));
    }
}
