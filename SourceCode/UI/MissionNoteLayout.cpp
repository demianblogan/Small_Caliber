#include "UI/MissionNoteLayout.h"

#include <algorithm>

namespace SmallCaliber::UI
{
    namespace
    {
        struct Sizes
        {
            float text;
            float row;
            float box;
            float heading;
        };

        constexpr Sizes MainSizes{.text = 22.0f, .row = 35.0f, .box = 21.0f, .heading = 23.0f};
        constexpr Sizes AdditionalSizes{.text = 17.5f, .row = 29.0f, .box = 17.0f, .heading = 18.0f};

        // A letter may take several bytes in UTF-8. All of them but the first one begin with the bits 10.
        std::size_t FindEndOfLetter(std::string_view text, std::size_t start)
        {
            std::size_t end = start + 1;
            while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
                ++end;

            return end;
        }

        // Numbers change while the note is shown. The text must not jump then, so every digit counts as a wide one.
        float MeasureNumber(const MissionNoteMotion::Entry& entry, float size, const MeasureText& measure)
        {
            std::string number = entry.FormatNumber();
            if (number.empty())
                return 0.0f;

            if (entry.total > 0 && !entry.secondsLeft.has_value())
                number = std::to_string(entry.total) + '/' + std::to_string(entry.total);
            std::ranges::replace_if(number, [](char letter) { return letter >= '0' && letter <= '9'; }, '8');

            return measure(number, size) * MissionNoteLayout::NumberGrowth;
        }

        MissionNoteLayout::Row CreateRow(const MissionNoteMotion::Entry& entry, std::size_t index, const Sizes& sizes,
                                         float top, const MeasureText& measure)
        {
            constexpr float BoxGap = 12.0f;
            constexpr float NumberGap = 14.0f;
            constexpr float LineShare = 1.12f;     // Of the size of the letters
            constexpr float Rise = 3.0f;           // Of the box above the middle of the row
            constexpr float BaselineShare = 0.66f; // Of the height of the row

            MissionNoteLayout::Row row;
            row.entry = index;
            row.top = top;
            row.boxSize = sizes.box;
            row.boxPlace = glm::vec2(MissionNoteLayout::Margin + 2.0f + sizes.box * 0.5f, top + sizes.row * 0.5f - Rise);
            row.textPlace = glm::vec2(MissionNoteLayout::Margin + 2.0f + sizes.box + BoxGap, top + sizes.row * BaselineShare);
            row.textSize = sizes.text;
            row.lineHeight = sizes.text * LineShare;
            row.numberEnd = MissionNoteLayout::Width - MissionNoteLayout::Margin;

            const float numberWidth = MeasureNumber(entry, sizes.text, measure);
            const float room = row.numberEnd - row.textPlace.x - (numberWidth > 0.0f ? numberWidth + NumberGap : 0.0f);
            row.lines = BreakText(entry.title, sizes.text, room, measure);
            row.height = sizes.row + row.lineHeight * static_cast<float>(row.lines.size() - 1);

            return row;
        }
    }

    std::vector<std::string> BreakText(std::string_view text, float size, float room, const MeasureText& measure)
    {
        std::vector<std::string> lines(1);
        while (!text.empty())
        {
            const std::size_t end = std::min(text.find(' '), text.size());
            const std::string_view word = text.substr(0, end);
            text.remove_prefix(std::min(end + 1, text.size()));
            if (word.empty())
                continue;

            std::string& line = lines.back();
            const std::string longer = line.empty() ? std::string(word) : line + ' ' + std::string(word);
            if (measure(longer, size) <= room)
            {
                line = longer;
                continue;
            }
            if (!line.empty())
                lines.emplace_back();

            for (std::size_t start = 0; start < word.size();)
            {
                const std::size_t next = FindEndOfLetter(word, start);
                const std::string_view letter = word.substr(start, next - start);
                if (!lines.back().empty() && measure(lines.back() + std::string(letter), size) > room)
                    lines.emplace_back();
                lines.back() += letter;
                start = next;
            }
        }

        return lines;
    }

    MissionNoteLayout CreateMissionNoteLayout(std::span<const MissionNoteMotion::Entry> entries, const MeasureText& measure)
    {
        constexpr float TopMargin = 18.0f;
        constexpr float DividerRoom = 8.0f;
        constexpr float HeadingRoom = 16.0f; // Below it
        constexpr float SectionRoom = 12.0f; // Below it
        constexpr float GrowTime = 0.3f;     // In seconds

        MissionNoteLayout layout;
        float y = TopMargin;
        for (const bool isAdditional : {false, true})
        {
            const Sizes& sizes = isAdditional ? AdditionalSizes : MainSizes;
            MissionNoteLayout::Section section{.isAdditional = isAdditional, .top = y, .headingSize = sizes.heading};
            section.hasDivider = !layout.sections.empty();
            float rowTop = y + (section.hasDivider ? DividerRoom : 0.0f) + sizes.heading;
            section.headingPlace = glm::vec2(MissionNoteLayout::Margin, rowTop);
            rowTop += HeadingRoom;
            for (std::size_t index = 0; index < entries.size(); ++index)
            {
                const MissionNoteMotion::Entry& entry = entries[index];
                if (entry.isAdditional != isAdditional || entry.appearAge <= 0.0f)
                    continue;

                section.rows.push_back(CreateRow(entry, index, sizes, rowTop, measure));
                rowTop += section.rows.back().height * std::min(entry.appearAge / GrowTime, 1.0f);
            }
            if (section.rows.empty())
                continue;

            y = rowTop + SectionRoom;
            layout.sections.push_back(std::move(section));
        }
        layout.height = y;

        return layout;
    }
}
