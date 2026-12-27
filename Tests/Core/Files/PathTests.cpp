#include "Core/Files/Path.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Core
{
    TEST(PathTests, FolderIsReplacedEverywhere)
    {
        EXPECT_EQ(ReplaceFolder("from C:/Users/Anna/a to C:/Users/Anna/b", "C:/Users/Anna", "~"), "from ~/a to ~/b");
    }

    TEST(PathTests, FolderIsFoundWithOtherSlashesAndLetters)
    {
        EXPECT_EQ(ReplaceFolder("load c:\\USERS\\anna\\Game\\a.dll", "C:/Users/Anna", "~"), "load ~\\Game\\a.dll");
    }

    TEST(PathTests, TextWithoutTheFolderStaysAsItIs)
    {
        EXPECT_EQ(ReplaceFolder("D:/Games/a.dll", "C:/Users/Anna", "~"), "D:/Games/a.dll");
        EXPECT_EQ(ReplaceFolder("D:/Games/a.dll", "", "~"), "D:/Games/a.dll");
        EXPECT_EQ(ReplaceFolder("", "C:/Users/Anna", "~"), "");
    }
}
