#include "Editor/LevelFiles.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"

#include <gtest/gtest.h>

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

    TEST_F(LevelFilesTests, OnlyPlainNewNamesAreAllowed)
    {
        for (const std::string_view name : {"Bridge", "Level2", "a"})
            EXPECT_TRUE(CheckNewLevelName(m_directory, name).has_value()) << name;
        for (const std::string_view name : {"", "2Level", "My Level", "..", "A/B", "Уровень", "River", "rIVER"})
            EXPECT_FALSE(CheckNewLevelName(m_directory, name).has_value()) << name;
    }

    TEST_F(LevelFilesTests, NewLevelCanBeSavedAndLoaded)
    {
        const auto level = Gameplay::LoadLevel(Gameplay::GetLevelPath(m_directory, "River"));

        ASSERT_TRUE(level.has_value()) << level.error();
        EXPECT_EQ(level->title, "River");
        EXPECT_EQ(level->border.size(), 4U);
    }

    TEST_F(LevelFilesTests, RenamedLevelKeepsItsPlaceInTheCampaign)
    {
        ASSERT_TRUE(RenameLevel(m_directory, m_campaign, "River", "Bridge").has_value());

        EXPECT_EQ(LoadCatalog().campaign, (std::vector<std::string>{"Bridge", "Forest"}));
        EXPECT_FALSE(std::filesystem::exists(m_directory / "River"));
    }

    TEST_F(LevelFilesTests, LevelOutsideOfTheCampaignCanBeRenamed)
    {
        ASSERT_TRUE(RenameLevel(m_directory, m_campaign, "Zigzag", "Maze").has_value());

        EXPECT_EQ(LoadCatalog().campaign, m_campaign);
        EXPECT_EQ(LoadCatalog().otherLevels, std::vector<std::string>{"Maze"});
    }

    TEST_F(LevelFilesTests, OtherLevelIsNeverReplaced)
    {
        EXPECT_FALSE(RenameLevel(m_directory, m_campaign, "River", "Zigzag").has_value());

        EXPECT_EQ(LoadCatalog().campaign, m_campaign);
        EXPECT_EQ(LoadCatalog().otherLevels, std::vector<std::string>{"Zigzag"});
    }
}
