#include "Core/Files/BinaryFile.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Core
{
    // Writes a file into the temporary folder of Windows and deletes it after the test.
    class BinaryFileTests : public testing::Test
    {
    protected:
        void WriteFile(std::string_view content) const
        {
            std::ofstream(m_path, std::ios::binary) << content;
        }

        void TearDown() override
        {
            std::filesystem::remove(m_path);
        }

        // Every test runs in its own process, several at a time, so each needs its own name.
        const std::filesystem::path m_path =
            std::filesystem::temp_directory_path() /
            (std::string("SmallCaliber") + testing::UnitTest::GetInstance()->current_test_info()->name() + ".bin");
    };

    TEST_F(BinaryFileTests, BytesAreReadUnchanged)
    {
        // Reading as text would turn \r\n into \n and stop at \x1A.
        WriteFile(std::string_view("a\r\n\x1A\0b", 6));

        const auto bytes = ReadBinaryFile(m_path);

        ASSERT_TRUE(bytes.has_value());
        const std::vector expected{std::byte{'a'},  std::byte{'\r'}, std::byte{'\n'},
                                   std::byte{0x1A}, std::byte{0},    std::byte{'b'}};
        EXPECT_EQ(*bytes, expected);
    }

    TEST_F(BinaryFileTests, EmptyFileGivesNoBytes)
    {
        WriteFile("");

        const auto bytes = ReadBinaryFile(m_path);

        ASSERT_TRUE(bytes.has_value());
        EXPECT_TRUE(bytes->empty());
    }

    TEST_F(BinaryFileTests, MissingFileIsNamedInTheMessage)
    {
        const auto bytes = ReadBinaryFile(m_path);

        ASSERT_FALSE(bytes.has_value());
        EXPECT_NE(bytes.error().find(m_path.filename().string()), std::string::npos);
    }

    TEST_F(BinaryFileTests, PathMayHaveLettersOfAnyLanguage)
    {
        const auto bytes = ReadBinaryFile(L"\u0422\u0430\u043D\u043A/\u6226\u8ECA.bin");

        ASSERT_FALSE(bytes.has_value());
        EXPECT_EQ(bytes.error(), "The file \u0422\u0430\u043D\u043A/\u6226\u8ECA.bin was not found");
    }
}
