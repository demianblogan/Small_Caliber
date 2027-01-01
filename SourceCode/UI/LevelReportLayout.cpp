#include "UI/LevelReportLayout.h"

#include <utility>

namespace SmallCaliber::UI
{
    namespace
    {
        struct Sizes
        {
            float heading;
            float text;
            float row;
            float box;
        };

        constexpr Sizes MainSizes{.heading = 30.0f, .text = 31.0f, .row = 46.0f, .box = 28.0f};
        constexpr Sizes AdditionalSizes{.heading = 24.0f, .text = 25.0f, .row = 38.0f, .box = 23.0f};

        LevelReportLayout::Row CreateRow(const Gameplay::MissionState& mission, std::size_t index, const Sizes& sizes,
                                         float top, const MeasureText& measure)
        {
            constexpr float TextStart = LevelReportLayout::Margin + 43.0f;
            constexpr float BoxMiddle = LevelReportLayout::Margin + 14.0f;
            constexpr float LineShare = 1.12f;    // Of the size of the letters
            constexpr float BaselineShare = 0.7f; // Of the height of the row

            return LevelReportLayout::Row{
                .mission = index,
                .boxPlace = glm::vec2(BoxMiddle, top + sizes.row * 0.5f),
                .boxSize = sizes.box,
                .textPlace = glm::vec2(TextStart, top + sizes.row * BaselineShare),
                .textSize = sizes.text,
                .lineHeight = sizes.text * LineShare,
                .lines = BreakText(mission.title, sizes.text, LevelReportLayout::Width - LevelReportLayout::Margin - TextStart,
                                   measure),
            };
        }
    }

    LevelReportLayout CreateLevelReportLayout(std::span<const Gameplay::MissionState> missions, const MeasureText& measure)
    {
        constexpr float Top = 134.0f; // Below the title and the stamp
        constexpr float HeadingRoom = 14.0f;
        constexpr float DividerRoom = 13.0f; // Above and below it
        constexpr float StatisticBaseline = 34.0f;
        constexpr float EndGap = 20.0f;
        constexpr float EndRoom = 195.0f;

        LevelReportLayout layout;
        float y = Top;
        for (const bool isAdditional : {false, true})
        {
            const Sizes& sizes = isAdditional ? AdditionalSizes : MainSizes;
            LevelReportLayout::Section section{.isAdditional = isAdditional,
                                               .headingPlace = glm::vec2(LevelReportLayout::Margin, y + sizes.heading),
                                               .headingSize = sizes.heading};
            float rowTop = y + sizes.heading + HeadingRoom;
            for (std::size_t index = 0; index < missions.size(); ++index)
            {
                if (missions[index].isAdditional != isAdditional || missions[index].isHidden)
                    continue;

                const LevelReportLayout::Row& row =
                    section.rows.emplace_back(CreateRow(missions[index], index, sizes, rowTop, measure));
                rowTop += sizes.row + row.lineHeight * static_cast<float>(row.lines.size() - 1);
            }
            if (section.rows.empty())
                continue;

            section.dividerTop = rowTop + DividerRoom;
            y = section.dividerTop + DividerRoom;
            layout.sections.push_back(std::move(section));
        }

        layout.firstStatistic = y + StatisticBaseline;
        layout.endTop = y + LevelReportLayout::StatisticPitch * static_cast<float>(LevelReportLayout::StatisticCount) + EndGap;
        layout.height = layout.endTop + EndRoom;

        return layout;
    }
}
