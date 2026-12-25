#include "Core/Files/TextFile.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace SmallCaliber::Core
{
    // Uses a folder in the temporary folder of Windows and deletes it after the test.
    class TextFileTests : public testing::Test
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
        const std::filesystem::path m_path = m_directory / L"\u0422\u0430\u043D\u043A" / "Text.json";
    };

    TEST_F(TextFileTests, WrittenTextIsReadUnchangedAndTheFolderIsCreated)
    {
        ASSERT_TRUE(WriteTextFile(m_path, "first\nsecond\r\n").has_value());

        EXPECT_EQ(ReadTextFile(m_path), "first\nsecond\r\n");
    }

    TEST_F(TextFileTests, WritingReplacesTheOldFileAndLeavesNothingBeside)
    {
        ASSERT_TRUE(WriteTextFile(m_path, "a long old text").has_value());
        ASSERT_TRUE(WriteTextFile(m_path, "new").has_value());

        EXPECT_EQ(ReadTextFile(m_path), "new");
        EXPECT_FALSE(std::filesystem::exists(m_path.parent_path() / "Text.json.tmp"));
    }

    TEST_F(TextFileTests, FailedWritingIsReported)
    {
        // A folder cannot be replaced by a file.
        std::filesystem::create_directories(m_path / "Inside");

        EXPECT_FALSE(WriteTextFile(m_path, "text").has_value());
    }
}
