#include "Editor/LevelFiles.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"

#include <gtest/gtest.h>

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Editor
{
    namespace
    {
        // The campaign with River and Forest, and the level Zigzag outside of it.
        class LevelFilesTests : public testing::Test
        {
        protected:
            void SetUp() override
            {
                // The tests run at the same time, so each has a folder of its own.
                m_directory =
                    std::filesystem::temp_directory_path() /
                    (std::string("SmallCaliberFiles") + testing::UnitTest::GetInstance()->current_test_info()->name());
                std::filesystem::remove_all(m_directory);
                for (const std::string_view name : {"River", "Forest", "Zigzag"})
                    ASSERT_TRUE(
                        Gameplay::SaveLevel(Gameplay::GetLevelPath(m_directory, name), CreateNewLevel(name)).has_value());
                ASSERT_TRUE(Gameplay::SaveCampaign(m_directory, m_campaign).has_value());
            }

            void TearDown() override
            {
                std::filesystem::remove_all(m_directory);
            }

            Gameplay::LevelCatalog LoadCatalog() const
            {
                const auto catalog = Gameplay::LoadLevelCatalog(m_directory);
                EXPECT_TRUE(catalog.has_value()) << catalog.error();

                return catalog.value_or(Gameplay::LevelCatalog{});
            }

            std::filesystem::path m_directory;
            std::vector<std::string> m_campaign{"River", "Forest"};
        };
    }

    TEST_F(LevelFilesTests, FolderIsNamedAfterTheTitle)
    {
        EXPECT_EQ(FindFolderName(m_directory, "Forest edge"), "ForestEdge");
        EXPECT_EQ(FindFolderName(m_directory, "../A/B: 2!"), "AB2");
        EXPECT_EQ(FindFolderName(m_directory, "Опушка"), "Level"); // Folders have only English letters
    }

    TEST_F(LevelFilesTests, FolderOfAnotherLevelIsNeverTaken)
    {
        for (const std::string_view title : {"River", "rIVER"})
        {
            const std::string name = FindFolderName(m_directory, title);
            EXPECT_FALSE(std::filesystem::exists(m_directory / name)) << name;
        }
    }

    TEST_F(LevelFilesTests, NewLevelCanBeSavedAndLoaded)
    {
        const auto level = Gameplay::LoadLevel(Gameplay::GetLevelPath(m_directory, "River"));

        ASSERT_TRUE(level.has_value()) << level.error();
        EXPECT_EQ(level->title, "River");
        EXPECT_EQ(level->border.size(), 4U);
    }

    TEST_F(LevelFilesTests, DeletedLevelLeavesTheCampaign)
    {
        const auto remove = [](const std::filesystem::path& folder) -> std::expected<void, std::string>
        {
            EXPECT_EQ(folder.filename(), "River");
            std::filesystem::remove_all(folder);

            return {};
        };

        ASSERT_TRUE(DeleteLevel(m_directory, LoadCatalog(), "River", remove).has_value());

        EXPECT_EQ(LoadCatalog().campaign, std::vector<std::string>{"Forest"});
        EXPECT_FALSE(LoadCatalog().titles.contains("River"));
    }

    TEST_F(LevelFilesTests, LastLevelOfTheCampaignAndTheOneForMeasurementsStay)
    {
        const Gameplay::LevelCatalog catalog{.campaign = {"River"}, .otherLevels = {"Zigzag", "TestGround"}, .titles = {}};

        EXPECT_FALSE(CanBeDeleted(catalog, "River"));
        EXPECT_FALSE(CanBeDeleted(catalog, "TestGround"));
        EXPECT_TRUE(CanBeDeleted(catalog, "Zigzag"));
    }

    TEST_F(LevelFilesTests, RenamedLevelStaysInItsFolder)
    {
        ASSERT_TRUE(ChangeTitle(m_directory, "River", "Опушка").has_value());

        EXPECT_EQ(LoadCatalog().campaign, m_campaign);
        EXPECT_EQ(LoadCatalog().titles.at("River"), "Опушка");
        EXPECT_EQ(LoadCatalog().titles.at("Forest"), "Forest");
    }
}
