#include "Core/Files/TextFile.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        class LevelCatalogTests : public testing::Test
        {
        protected:
            void SetUp() override
            {
                // The tests run at the same time, so each has a folder of its own.
                m_directory =
                    std::filesystem::temp_directory_path() /
                    (std::string("SmallCaliberLevels") + testing::UnitTest::GetInstance()->current_test_info()->name());
                std::filesystem::remove_all(m_directory);
                std::filesystem::create_directories(m_directory);
            }

            void TearDown() override
            {
                std::filesystem::remove_all(m_directory);
            }

            void WriteCampaign(std::string_view text) const
            {
                ASSERT_TRUE(Core::WriteTextFile(m_directory / "Campaign.json", text).has_value());
            }

            void AddLevel(std::string_view name) const
            {
                const std::filesystem::path path = GetLevelPath(m_directory, name);
                std::filesystem::create_directories(path.parent_path());
                ASSERT_TRUE(Core::WriteTextFile(path, "{}").has_value());
            }

            std::filesystem::path m_directory;
        };
    }

    TEST_F(LevelCatalogTests, CampaignKeepsItsOrderAndOthersAreSorted)
    {
        WriteCampaign(R"({"levels": ["River", "Forest"]})");
        for (const std::string_view name : {"Forest", "River", "Zigzag", "Empty"})
            AddLevel(name);
        std::filesystem::create_directories(m_directory / "NoLevel");

        const auto catalog = LoadLevelCatalog(m_directory);

        ASSERT_TRUE(catalog.has_value()) << catalog.error();
        EXPECT_EQ(catalog->campaign, (std::vector<std::string>{"River", "Forest"}));
        EXPECT_EQ(catalog->otherLevels, (std::vector<std::string>{"Empty", "Zigzag"}));
    }

    TEST_F(LevelCatalogTests, TitleOfTheFileIsShown)
    {
        WriteCampaign(R"({"levels": ["Forest", "River"]})");
        for (const std::string_view name : {"Forest", "River", "Meadow"})
            AddLevel(name);
        ASSERT_TRUE(Core::WriteTextFile(GetLevelPath(m_directory, "River"), R"({"title": "The Wide River"})").has_value());
        ASSERT_TRUE(Core::WriteTextFile(GetLevelPath(m_directory, "Meadow"), R"({"title": "A Meadow"})").has_value());

        const auto catalog = LoadLevelCatalog(m_directory);

        ASSERT_TRUE(catalog.has_value()) << catalog.error();
        EXPECT_EQ(GetTitleWithNumber(*catalog, "River"), "Level 2. The Wide River");
        EXPECT_EQ(GetTitleWithNumber(*catalog, "Meadow"), "A Meadow");
        EXPECT_EQ(GetTitleWithNumber(*catalog, "Forest"), "Level 1. Forest"); // Its file has no title
    }

    TEST(CampaignTests, NextLevelIsFound)
    {
        const LevelCatalog catalog{.campaign = {"River", "Forest"}, .otherLevels = {"Meadow"}, .titles = {}};

        EXPECT_EQ(FindNextLevel(catalog, "River"), "Forest");
        EXPECT_EQ(FindNextLevel(catalog, "Forest"), std::nullopt);
        EXPECT_EQ(FindNextLevel(catalog, "Meadow"), std::nullopt);
    }

    TEST_F(LevelCatalogTests, MissingLevelIsNamed)
    {
        WriteCampaign(R"({"levels": ["Forest"]})");

        const auto catalog = LoadLevelCatalog(m_directory);

        ASSERT_FALSE(catalog.has_value());
        EXPECT_NE(catalog.error().find("\"Forest\""), std::string::npos);
    }

    TEST_F(LevelCatalogTests, CampaignIsNeeded)
    {
        AddLevel("Forest");

        EXPECT_FALSE(LoadLevelCatalog(m_directory).has_value());
    }

    TEST(CampaignTests, MistakesAreReported)
    {
        EXPECT_TRUE(ParseCampaign(R"({"levels": ["Forest"]})").has_value());
        for (const std::string_view text : {"", "[]", "{}", R"({"levels": []})", R"({"levels": "Forest"})",
                                            R"({"levels": [1]})", R"({"levels": [""]})", R"({"levels": ["A", "A"]})"})
            EXPECT_FALSE(ParseCampaign(text).has_value()) << text;
    }

    TEST(CampaignTests, AllLevelsOfTheGameCanBeLoaded)
    {
        const std::filesystem::path directory = std::filesystem::path(ASSETS_DIRECTORY) / "Levels";
        const auto catalog = LoadLevelCatalog(directory);
        ASSERT_TRUE(catalog.has_value()) << catalog.error();

        std::vector<std::string> names = catalog->campaign;
        names.append_range(catalog->otherLevels);
        for (const std::string& name : names)
        {
            const auto level = LoadLevel(GetLevelPath(directory, name));
            EXPECT_TRUE(level.has_value()) << level.error();
        }
    }
}
