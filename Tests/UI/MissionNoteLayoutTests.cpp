#include "UI/MissionNoteLayout.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::UI
{
    namespace
    {
        using Entry = MissionNoteMotion::Entry;

        // Every byte is half as wide as high.
        float Measure(std::string_view text, float size)
        {
            return static_cast<float>(text.size()) * size * 0.5f;
        }

        std::string Join(const std::vector<std::string>& lines)
        {
            std::string text;
            for (const std::string& line : lines)
                text += (text.empty() ? "" : " ") + line;

            return text;
        }

        constexpr std::string_view LongTitle = "Bring the prisoner to the exit before the enemies blow up the last bridge";
    }

    TEST(MissionNoteLayoutTests, TextIsDividedBetweenWords)
    {
        EXPECT_EQ(BreakText("one two three", 2.0f, 7.0f, Measure), (std::vector<std::string>{"one two", "three"}));
        EXPECT_EQ(BreakText("one", 2.0f, 7.0f, Measure), (std::vector<std::string>{"one"}));
        EXPECT_EQ(BreakText("abcdefghij", 2.0f, 4.0f, Measure), (std::vector<std::string>{"abcd", "efgh", "ij"}));
    }

    TEST(MissionNoteLayoutTests, LettersOfSeveralBytesAreNotDivided)
    {
        // Four Cyrillic letters with two bytes each.
        EXPECT_EQ(BreakText("\xD0\xA2\xD0\xB0\xD0\xBD\xD0\xBA", 2.0f, 5.0f, Measure),
                  (std::vector<std::string>{"\xD0\xA2\xD0\xB0", "\xD0\xBD\xD0\xBA"}));
    }

    TEST(MissionNoteLayoutTests, LongMissionNeverRunsIntoItsNumber)
    {
        const std::vector<Entry> entries{
            {.title = std::string(LongTitle), .secondsLeft = 600.0f, .appearAge = 100.0f},
            {.title = std::string(LongTitle), .total = 12, .appearAge = 100.0f},
            {.title = std::string(60, 'w'), .isAdditional = true, .total = 4, .appearAge = 100.0f},
        };
        const MissionNoteLayout layout = CreateMissionNoteLayout(entries, Measure);
        ASSERT_EQ(layout.sections.size(), 2);

        for (const MissionNoteLayout::Section& section : layout.sections)
            for (const MissionNoteLayout::Row& row : section.rows)
            {
                // At its largest: every digit at the end of the mission and just after a change.
                const Entry& entry = entries[row.entry];
                const std::string number =
                    entry.total > 0 ? std::to_string(entry.total) + "/" + std::to_string(entry.total) : entry.FormatNumber();
                const float numberStart = row.numberEnd - Measure(number, row.textSize) * MissionNoteLayout::NumberGrowth;
                EXPECT_GE(row.lines.size(), 2);
                for (const std::string& line : row.lines)
                    EXPECT_LT(row.textPlace.x + Measure(line, row.textSize), numberStart) << line;
            }
        EXPECT_EQ(Join(layout.sections[0].rows[0].lines), LongTitle);

        // The next mission begins below the last line.
        const MissionNoteLayout::Row& first = layout.sections[0].rows[0];
        const float lastLine = first.textPlace.y + first.lineHeight * static_cast<float>(first.lines.size() - 1);
        EXPECT_GT(layout.sections[0].rows[1].textPlace.y - first.textSize, lastLine);
    }

    TEST(MissionNoteLayoutTests, GrowsForANewMission)
    {
        std::vector<Entry> entries{{.title = "First", .appearAge = 100.0f}, {.title = "Second", .appearAge = -0.5f}};
        const float oldHeight = CreateMissionNoteLayout(entries, Measure).height;

        entries[1].appearAge = 0.1f;
        const float middleHeight = CreateMissionNoteLayout(entries, Measure).height;
        EXPECT_GT(middleHeight, oldHeight);

        entries[1].appearAge = 1.0f;
        EXPECT_GT(CreateMissionNoteLayout(entries, Measure).height, middleHeight);
    }
}
