#include "Core/Files/ProjectDirectory.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Core
{
    TEST(ProjectDirectoryTests, IsFoundFromAFolderInside)
    {
        const std::filesystem::path assets(ASSETS_DIRECTORY);

        EXPECT_EQ(FindProjectDirectory(assets / "Models"), assets.parent_path());
        EXPECT_EQ(FindProjectDirectory(assets.parent_path()), assets.parent_path());
    }

    TEST(ProjectDirectoryTests, IsEmptyOutsideOfTheProject)
    {
        EXPECT_TRUE(FindProjectDirectory(std::filesystem::temp_directory_path()).empty());
        EXPECT_TRUE(FindProjectDirectory({}).empty());
    }
}
