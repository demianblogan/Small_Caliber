#include "Gameplay/LevelTexts.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace SmallCaliber::Gameplay
{
    TEST(LevelTextsTests, ReadsEnglishBesideOtherLanguages)
    {
        const auto texts = ParseLevelTexts(R"({
            "Camp": {"english": "Reach the camp", "russian": "Доберись до лагеря"},
            "Scouts": {"english": "Destroy all Scouts"}
        })");

        ASSERT_TRUE(texts.has_value()) << texts.error();
        EXPECT_EQ(*texts, (LevelTexts{{"Camp", "Reach the camp"}, {"Scouts", "Destroy all Scouts"}}));
    }

    TEST(LevelTextsTests, MistakesAreReported)
    {
        EXPECT_FALSE(ParseLevelTexts("").has_value());
        EXPECT_FALSE(ParseLevelTexts("[]").has_value());
        for (const char* text : {R"({"Camp": "Reach the camp"})", R"({"Camp": {"russian": "Лагерь"}})",
                                 R"({"Camp": {"english": ""}})", R"({"Camp": {"english": 5}})"})
        {
            const auto texts = ParseLevelTexts(text);
            ASSERT_FALSE(texts.has_value()) << text;
            EXPECT_NE(texts.error().find("Camp"), std::string::npos);
        }
    }

    TEST(LevelTextsTests, LevelWithoutTheFileHasNoTexts)
    {
        const auto texts =
            LoadLevelTexts(GetLevelTextsPath(std::filesystem::temp_directory_path() / "Nowhere" / "Level.json"));

        ASSERT_TRUE(texts.has_value());
        EXPECT_TRUE(texts->empty());
    }
}
