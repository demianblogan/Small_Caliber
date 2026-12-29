#include "Core/Files/TextFile.h"
#include "Editor/LevelDocument.h"
#include "Editor/LevelFiles.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"

#include <gtest/gtest.h>

#include <chrono>
#include <filesystem>
#include <string>

namespace SmallCaliber::Editor
{
    using Gameplay::Level;

    namespace
    {
        // A level Meadow in a file, open and not changed yet.
        class LevelDocumentTests : public testing::Test
        {
        protected:
            void SetUp() override
            {
                // The tests run at the same time, so each has a folder of its own.
                m_directory =
                    std::filesystem::temp_directory_path() /
                    (std::string("SmallCaliberDocument") + testing::UnitTest::GetInstance()->current_test_info()->name());
                std::filesystem::remove_all(m_directory);
                m_level = CreateNewLevel("Meadow");
                ASSERT_TRUE(Gameplay::SaveLevel(GetPath(), m_level).has_value());
                Open(m_document);
            }

            void TearDown() override
            {
                std::filesystem::remove_all(m_directory);
            }

            void Open(LevelDocument& document) const
            {
                document.Open(LevelLocation{.directory = m_directory / "Levels",
                                            .autosaveDirectory = m_directory / "Autosaves",
                                            .name = "Meadow"},
                              m_level);
            }

            std::filesystem::path GetPath() const
            {
                return Gameplay::GetLevelPath(m_directory / "Levels", "Meadow");
            }

            Level CreateChangedLevel() const
            {
                Level level = m_level;
                level.playerPlace = {5.0f, -3.0f};

                return level;
            }

            // As another program would do it, surely at another time than the last write.
            void WriteOutside(const std::string& text) const
            {
                const auto time = std::filesystem::last_write_time(GetPath());
                ASSERT_TRUE(Core::WriteTextFile(GetPath(), text).has_value());
                std::filesystem::last_write_time(GetPath(), time + std::chrono::seconds(2));
            }

            std::filesystem::path m_directory;
            Level m_level;
            LevelDocument m_document;
        };
    }

    TEST_F(LevelDocumentTests, ChangeIsKeptUntilItIsUndone)
    {
        EXPECT_FALSE(m_document.IsChanged());

        ASSERT_TRUE(m_document.Update(CreateChangedLevel()).has_value());
        EXPECT_TRUE(m_document.IsChanged());
        EXPECT_TRUE(std::filesystem::exists(m_directory / "Autosaves" / "Meadow.json"));

        ASSERT_TRUE(m_document.Update(m_level).has_value());
        EXPECT_FALSE(m_document.IsChanged());
        EXPECT_FALSE(std::filesystem::exists(m_directory / "Autosaves" / "Meadow.json"));
    }

    TEST_F(LevelDocumentTests, NextRunFindsChangesThatWereNotSaved)
    {
        ASSERT_TRUE(m_document.Update(CreateChangedLevel()).has_value());

        LevelDocument nextDocument;
        Open(nextDocument);
        const auto autosave = nextDocument.LoadAutosave();

        ASSERT_TRUE(autosave.has_value()) << autosave.error();
        ASSERT_TRUE(autosave->has_value());
        EXPECT_EQ((*autosave)->playerPlace, CreateChangedLevel().playerPlace);

        nextDocument.RemoveAutosave();
        EXPECT_FALSE(nextDocument.LoadAutosave()->has_value());
    }

    TEST_F(LevelDocumentTests, SavedLevelIsInItsFileAndHasNoAutosave)
    {
        ASSERT_TRUE(m_document.Update(CreateChangedLevel()).has_value());
        ASSERT_TRUE(m_document.Save(CreateChangedLevel()).has_value());

        EXPECT_FALSE(m_document.IsChanged());
        EXPECT_FALSE(m_document.LoadAutosave()->has_value());
        EXPECT_FALSE(m_document.LoadOutsideChange()->has_value()); // It was not another program
        const auto level = Gameplay::LoadLevel(GetPath());
        ASSERT_TRUE(level.has_value()) << level.error();
        EXPECT_EQ(level->playerPlace, CreateChangedLevel().playerPlace);
    }

    TEST_F(LevelDocumentTests, OutsideChangeIsReportedOnce)
    {
        EXPECT_FALSE(m_document.LoadOutsideChange()->has_value());

        WriteOutside(Gameplay::ConvertToJSON(CreateChangedLevel()));
        const auto change = m_document.LoadOutsideChange();

        ASSERT_TRUE(change.has_value()) << change.error();
        ASSERT_TRUE(change->has_value());
        EXPECT_EQ((*change)->playerPlace, CreateChangedLevel().playerPlace);
        EXPECT_TRUE(m_document.IsChanged()); // The editor still has the other one
        EXPECT_FALSE(m_document.LoadOutsideChange()->has_value());
    }

    TEST_F(LevelDocumentTests, SpacesAreNoChange)
    {
        WriteOutside(Gameplay::ConvertToJSON(m_level) + "\n\n");

        EXPECT_FALSE(m_document.LoadOutsideChange()->has_value());
        EXPECT_FALSE(m_document.IsChanged());
    }

    TEST_F(LevelDocumentTests, BrokenFileIsReportedAndCanBeReplaced)
    {
        WriteOutside("{");

        EXPECT_FALSE(m_document.LoadOutsideChange().has_value());
        EXPECT_TRUE(m_document.IsChanged());
        EXPECT_TRUE(m_document.Save(m_level).has_value());
        EXPECT_TRUE(Gameplay::LoadLevel(GetPath()).has_value());
    }

    TEST_F(LevelDocumentTests, AutosaveGetsTheNewName)
    {
        ASSERT_TRUE(m_document.Update(CreateChangedLevel()).has_value());
        ASSERT_TRUE(m_document.Rename("Field", CreateChangedLevel()).has_value());

        EXPECT_FALSE(std::filesystem::exists(m_directory / "Autosaves" / "Meadow.json"));
        EXPECT_TRUE(std::filesystem::exists(m_directory / "Autosaves" / "Field.json"));
    }
}
