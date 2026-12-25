#include "Platform/ExecutableDirectory.h"

#include <gtest/gtest.h>

#include <filesystem>

namespace SmallCaliber::Platform
{
    TEST(ExecutableDirectory, ContainsTestProgram)
    {
        EXPECT_TRUE(std::filesystem::exists(GetExecutableDirectory() / "SmallCaliberTests.exe"));
    }
}
