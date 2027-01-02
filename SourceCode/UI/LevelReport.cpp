#include "UI/LevelReport.h"

#include "Core/Math/RandomGenerator.h"
#include "UI/LevelReportLayout.h"
#include "UI/PaperShapes.h"
#include "UI/ScreenShapes.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SmallCaliber::UI
{
    namespace
    {
        using namespace Screen;
        using Gameplay::LevelResult;
        using Gameplay::MissionState;
        using Layout = LevelReportLayout;

        constexpr glm::vec2 StampSize(316.0f, 148.0f);
        constexpr float ButtonHeight = 66.0f;

        // When everything comes, in seconds since the report is shown.
        struct Schedule
        {
            static constexpr float FirstRow = 0.9f;
            static constexpr float RowPitch = 0.1f;
            static constexpr float StarPitch = 0.25f;
            static constexpr float ButtonTime = 0.4f; // Until they stand still and can be clicked

            float stamp;
            float stars;
            float buttons;
        };

        Schedule PlanSchedule(const Layout& layout)
        {
            std::size_t rowCount = Layout::StatisticCount;
            for (const Layout::Section& section : layout.sections)
                rowCount += section.rows.size();

            const float stamp = Schedule::FirstRow + Schedule::RowPitch * static_cast<float>(rowCount) + 0.35f;

            return Schedule{.stamp = stamp, .stars = stamp + 0.3f, .buttons = stamp + 0.7f};
        }

        // From 0 to 1, fast at first.
        float Ease(float age, float time)
        {
            const float rest = 1.0f - std::clamp(age / time, 0.0f, 1.0f);

            return 1.0f - rest * rest * rest;
        }

        std::string FormatTime(int seconds)
        {
            return std::format("{}:{:02}", seconds / 60, seconds % 60);
        }

        // Darkens the game, most of all at the edges of the screen.
        void DrawShade(ImDrawList& list, glm::vec2 screen, const glm::vec3& color, float share)
        {
            constexpr int CellCount = 12;
            constexpr int CornerCount = CellCount + 1;
            constexpr float MiddleAlpha = 0.4f;
            constexpr float EdgeAlpha = 0.74f;

            list.PrimReserve(CellCount * CellCount * 6, CornerCount * CornerCount);
            const unsigned int first = list._VtxCurrentIdx;
            for (int row = 0; row < CellCount; ++row)
                for (int column = 0; column < CellCount; ++column)
                    for (const int corner : {0, 1, CornerCount + 1, 0, CornerCount + 1, CornerCount})
                        list.PrimWriteIdx(
                            static_cast<ImDrawIdx>(first + static_cast<unsigned int>(row * CornerCount + column + corner)));
            for (int row = 0; row < CornerCount; ++row)
                for (int column = 0; column < CornerCount; ++column)
                {
                    const glm::vec2 place = glm::vec2(column, row) / static_cast<float>(CellCount);
                    const float distance = std::min(glm::length(place - 0.5f) / glm::length(glm::vec2(0.5f)), 1.0f);
                    list.PrimWriteVtx(ToVector(place * screen), ImGui::GetFontTexUvWhitePixel(),
                                      ToColor(color, glm::mix(MiddleAlpha, EdgeAlpha, distance) * share));
                }
        }

        // A bent wire with a round end at both sides.
        void DrawWire(ImDrawList& list, const View& view, std::span<const glm::vec2> points, float width,
                      const glm::vec3& color, float alpha)
        {
            std::vector<ImVec2> places;
            for (const glm::vec2 point : points)
                places.push_back(ToVector(view.Show(point)));
            list.AddPolyline(places.data(), static_cast<int>(places.size()), ToColor(color, alpha), ImDrawFlags_None,
                             width * view.scale);
            if (alpha < 1.0f)
                return; // The ends would be seen through the wire

            list.AddCircleFilled(places.front(), width * 0.5f * view.scale, ToColor(color));
            list.AddCircleFilled(places.back(), width * 0.5f * view.scale, ToColor(color));
        }

        void AddArc(std::vector<glm::vec2>& points, glm::vec2 middle, float radius, float start, float end)
        {
            constexpr int StepCount = 20;

            for (int step = 0; step <= StepCount; ++step)
            {
                const float angle = glm::mix(start, end, static_cast<float>(step) / static_cast<float>(StepCount));
                points.push_back(middle + radius * glm::vec2(std::cos(angle), std::sin(angle)));
            }
        }

        // One wire holds the sheet: its first end is behind the paper and the rest in front of it.
        struct Clip
        {
            static constexpr glm::vec2 Place{24.0f, -44.0f};
            static constexpr float PaperTop = -Place.y; // Seen from the clip

            static void DrawMetal(ImDrawList& list, const View& view, std::span<const glm::vec2> points)
            {
                DrawWire(list, view, points, 9.0f, FromBytes(57, 66, 76), 1.0f);
                DrawWire(list, view, points, 7.0f, FromBytes(125, 138, 150), 1.0f);
                DrawWire(list, view.Move(glm::vec2(-0.8f)), points, 4.4f, FromBytes(185, 197, 207), 1.0f);
                DrawWire(list, view.Move(glm::vec2(-1.7f, -1.6f)), points, 1.7f, White, 1.0f);
            }

            static void DrawBack(ImDrawList& list, const View& paper)
            {
                DrawMetal(list, paper.Move(Place), std::array{glm::vec2(8.0f, 80.0f), glm::vec2(8.0f, 38.0f)});
            }

            static void DrawFront(ImDrawList& list, const View& paper)
            {
                constexpr float Pi = glm::pi<float>();
                constexpr glm::vec2 ShadowShift(7.0f, 8.0f);
                constexpr int ShadowLayerCount = 5;
                constexpr float ShadowLayerWidth = 2.6f;

                const View view = paper.Move(Place);
                std::vector<glm::vec2> lower;
                AddArc(lower, glm::vec2(36.0f, 128.0f), 13.0f, 0.0f, Pi);
                lower.emplace_back(23.0f, 62.0f);

                // Only on the paper.
                std::vector<glm::vec2> shadow{glm::vec2(49.0f, PaperTop - ShadowShift.y + 1.0f)};
                shadow.insert(shadow.end(), lower.begin(), lower.end());
                for (int layer = 0; layer < ShadowLayerCount; ++layer)
                    DrawWire(list, view.Move(ShadowShift), shadow, 4.0f + ShadowLayerWidth * static_cast<float>(layer),
                             FromBytes(59, 42, 10), 0.13f);

                std::vector<glm::vec2> wire{glm::vec2(8.0f, 39.5f)};
                AddArc(wire, glm::vec2(28.5f, 36.0f), 20.5f, Pi, 2.0f * Pi);
                wire.insert(wire.end(), lower.begin(), lower.end());
                DrawMetal(list, view, wire);
            }
        };

        // A spot where the stamp has left no ink. All of them have the color of the paper, so they are seen only on the ink:
        // its edges become ragged and its areas grainy, whatever is written on the stamp.
        struct InkGap
        {
            glm::vec2 place;
            std::array<glm::vec2, 3> corners;
        };

        std::vector<InkGap> CreateInkGaps()
        {
            constexpr int SmallCount = 1900;
            constexpr int LargeCount = 110;
            constexpr float Margin = 4.0f; // The ink begins there

            Core::RandomGenerator random(7);
            std::vector<InkGap> gaps;
            for (int number = 0; number < SmallCount + LargeCount; ++number)
            {
                const float size = number < SmallCount ? random.Generate(0.6f, 1.5f) : random.Generate(1.6f, 2.8f);
                InkGap& gap = gaps.emplace_back();
                gap.place =
                    glm::vec2(random.Generate(Margin, StampSize.x - Margin), random.Generate(Margin, StampSize.y - Margin));
                const float turn = random.Generate(0.0f, glm::two_pi<float>());
                for (std::size_t corner = 0; corner < gap.corners.size(); ++corner)
                {
                    const float angle = turn + glm::two_pi<float>() * static_cast<float>(corner) / 3.0f;
                    gap.corners[corner] = size * random.Generate(0.6f, 1.2f) * glm::vec2(std::cos(angle), std::sin(angle));
                }
            }

            return gaps;
        }

        void DrawInkGaps(ImDrawList& list, const View& view)
        {
            static const std::vector<InkGap> Gaps = CreateInkGaps();

            const int count = static_cast<int>(Gaps.size()) * 3;
            list.PrimReserve(count, count);
            for (const InkGap& gap : Gaps)
                for (const glm::vec2 corner : gap.corners)
                    list.PrimVtx(ToVector(view.Show(gap.place + corner)), ImGui::GetFontTexUvWhitePixel(), ToColor(White));

            // Places where the stamp was not pressed hard.
            struct PaleSpot
            {
                glm::vec2 place;
                float radius;
            };

            constexpr std::array Spots{PaleSpot{{38.0f, 30.0f}, 26.0f},   PaleSpot{{236.0f, 8.0f}, 24.0f},
                                       PaleSpot{{250.0f, 112.0f}, 34.0f}, PaleSpot{{150.0f, 62.0f}, 22.0f},
                                       PaleSpot{{96.0f, 138.0f}, 24.0f},  PaleSpot{{306.0f, 70.0f}, 20.0f}};
            constexpr int LayerCount = 6;
            for (const PaleSpot& spot : Spots)
                for (int layer = 1; layer <= LayerCount; ++layer)
                    list.AddCircleFilled(ToVector(view.Show(spot.place)),
                                         spot.radius * view.scale * static_cast<float>(layer) / LayerCount,
                                         ToColor(White, 0.045f));
        }

        void AddStarShape(std::vector<glm::vec2>& corners, float size)
        {
            // Of a star in a square from -50 to 50.
            constexpr std::array Corners{glm::vec2(0.0f, -44.0f),  glm::vec2(13.0f, -15.0f), glm::vec2(44.0f, -12.0f),
                                         glm::vec2(21.0f, 9.0f),   glm::vec2(28.0f, 40.0f),  glm::vec2(0.0f, 24.0f),
                                         glm::vec2(-28.0f, 40.0f), glm::vec2(-21.0f, 9.0f),  glm::vec2(-44.0f, -12.0f),
                                         glm::vec2(-13.0f, -15.0f)};

            for (const glm::vec2 corner : Corners)
                corners.push_back(corner * size / 100.0f);
        }

        void DrawStarOutline(ImDrawList& list, const View& view, std::span<const glm::vec2> corners, float width, ImU32 color)
        {
            for (std::size_t index = 0; index < corners.size(); ++index)
                DrawStroke(list, view, corners[index], corners[(index + 1) % corners.size()], 1.0f, width, color);
        }

        // The middle is the origin of the view. Pale stars were not won.
        void DrawStar(ImDrawList& list, const View& view, float size, bool isWon, float edgeWidth)
        {
            std::vector<glm::vec2> corners;
            AddStarShape(corners, size);
            DrawStarOutline(list, view, corners, edgeWidth, ToColor(White));
            DrawStarOutline(list, view, corners, size * 0.05f,
                            ToColor(isWon ? FromBytes(224, 138, 0) : FromBytes(139, 151, 163)));
            FillConcavePolygon(list, view, corners, ToColor(isWon ? FromBytes(255, 201, 40) : FromBytes(195, 204, 212)));
        }

        // Draws the sheet and everything on it, as it is at this moment.
        class SheetPainter
        {
        public:
            SheetPainter(ImDrawList& list, const View& view, const Layout& layout, const Schedule& schedule, float age,
                         const Font& handwriting, const Font& numberFont)
                : m_list(&list)
                , m_view(view)
                , m_layout(&layout)
                , m_schedule(schedule)
                , m_age(age)
                , m_handwriting(handwriting)
                , m_numberFont(numberFont)
            {}

            void Draw(const LevelResult& result, std::span<const MissionState> missions, std::string_view levelTitle)
            {
                Clip::DrawBack(*m_list, m_view);
                DrawPaper(*m_list, m_view, glm::vec2(Layout::Width, m_layout->height));
                DrawTitle(levelTitle);
                for (const Layout::Section& section : m_layout->sections)
                    DrawSection(section, missions);
                DrawStatistics(result);
                if (result.isWon)
                    DrawStars(result, FindStars(result, missions));
                else
                    DrawDefeat(missions);
                DrawStamp(result.isWon);
                Clip::DrawFront(*m_list, m_view);
            }

        private:
            void WriteByHand(glm::vec2 place, std::string_view text, float size, const glm::vec3& color,
                             float alpha = 1.0f) const
            {
                Write(*m_list, m_view, m_handwriting, place, text, size, ToColor(color, alpha));
            }

            void WriteInMiddle(glm::vec2 place, std::string_view text, float size, const glm::vec3& color,
                               float alpha = 1.0f) const
            {
                WriteByHand(place - glm::vec2(MeasureWidth(m_handwriting, text, size) * 0.5f, 0.0f), text, size, color, alpha);
            }

            // Lets everything since this vertex come from the left.
            void EnterRow(int firstVertex, float start) const
            {
                constexpr float Way = 30.0f;
                constexpr float Time = 0.35f;

                const float share = Ease(m_age - start, Time);
                MoveDrawn(*m_list, firstVertex, m_view, m_view.Move(glm::vec2(Way * (share - 1.0f), 0.0f)), share);
            }

            float PlanNextRow()
            {
                return Schedule::FirstRow + Schedule::RowPitch * static_cast<float>(m_rowCount++);
            }

            void DrawTitle(std::string_view levelTitle) const
            {
                constexpr float Left = 102.0f; // Beside the clip
                constexpr float Room = Layout::Width - 22.0f - StampSize.x - 12.0f - Left;
                constexpr float UsualSize = 26.0f;

                WriteByHand(glm::vec2(Left, 82.0f), "Battle Report", 50.0f, Ink);
                const float width = MeasureWidth(m_handwriting, levelTitle, UsualSize);
                WriteByHand(glm::vec2(Left, 116.0f), levelTitle, UsualSize * std::min(Room / std::max(width, 1.0f), 1.0f),
                            BrownInk);
            }

            void DrawSection(const Layout::Section& section, std::span<const MissionState> missions)
            {
                DrawPaperHeading(*m_list, m_view, m_handwriting, section.headingPlace,
                                 section.isAdditional ? "Additional Missions" : "Main Missions", section.headingSize,
                                 section.isAdditional ? BrownInk : DarkRedInk);
                for (const Layout::Row& row : section.rows)
                {
                    const float start = PlanNextRow();
                    const int firstVertex = m_list->VtxBuffer.Size;
                    DrawBox(*m_list, m_view, row.boxPlace, row.boxSize, ToColor(Ink));
                    for (std::size_t line = 0; line < row.lines.size(); ++line)
                        WriteByHand(row.textPlace + glm::vec2(0.0f, row.lineHeight * static_cast<float>(line)),
                                    row.lines[line], row.textSize, Ink);

                    // What is still open at the end was not managed.
                    constexpr float MarkDelay = 0.25f;
                    const float markAge = m_age - start - MarkDelay;
                    if (missions[row.mission].result == Gameplay::MissionResult::Done)
                        DrawTick(*m_list, m_view, row.boxPlace, row.boxSize * 0.66f, markAge, ToColor(GreenInk));
                    else
                        DrawCross(*m_list, m_view, row.boxPlace, row.boxSize * 0.7f, markAge, ToColor(RedInk));
                    EnterRow(firstVertex, start);
                }
                DrawPaperDivider(*m_list, m_view, glm::vec2(Layout::Margin, section.dividerTop),
                                 Layout::Width - 2.0f * Layout::Margin);
            }

            // The value ends at this place. Returns where the dots before it end.
            float WriteValue(float end, float y, std::string_view text, const glm::vec3& color) const
            {
                const float start = end - MeasureWidth(m_handwriting, text, StatisticSize);
                WriteByHand(glm::vec2(start, y), text, StatisticSize, color);

                return start;
            }

            void DrawStatistics(const LevelResult& result)
            {
                const Gameplay::BattleCounts& counts = result.counts;
                const std::array<std::pair<std::string_view, std::string>, Layout::StatisticCount> rows{{
                    {"Time", FormatTime(result.GetSeconds())},
                    {"Enemies destroyed", std::format("{}/{}", counts.destroyedEnemies, counts.enemies)},
                    {"Accuracy", std::format("{}%", counts.CalculateAccuracy())},
                    {"Hits taken", std::to_string(counts.hitsTaken)},
                }};
                float y = m_layout->firstStatistic;
                for (std::size_t index = 0; index < rows.size(); ++index, y += Layout::StatisticPitch)
                {
                    constexpr float DotGap = 10.0f;
                    constexpr float DotPitch = 7.0f;

                    const int firstVertex = m_list->VtxBuffer.Size;
                    const auto& [name, value] = rows[index];
                    WriteByHand(glm::vec2(Layout::Margin, y), name, StatisticSize, Ink);

                    const bool isTimeForStar = index == 0 && result.starSeconds.has_value();
                    const float end =
                        Layout::Width - Layout::Margin - (isTimeForStar ? DrawStarTime(y, *result.starSeconds) : 0.0f);
                    const glm::vec3 color = !isTimeForStar || !result.isWon              ? Ink
                                            : result.GetSeconds() <= *result.starSeconds ? GreenInk
                                                                                         : RedInk;
                    const float dotsEnd = WriteValue(end, y, value, color) - DotGap;
                    for (float x = Layout::Margin + MeasureWidth(m_handwriting, name, StatisticSize) + DotGap; x < dotsEnd;
                         x += DotPitch)
                        m_list->AddCircleFilled(ToVector(m_view.Show(glm::vec2(x, y))), 1.5f * m_view.scale,
                                                ToColor(Ink, 0.4f));
                    EnterRow(firstVertex, PlanNextRow());
                }
            }

            // In which time the level had to be finished for a star. Returns how wide it is.
            float DrawStarTime(float y, int seconds) const
            {
                constexpr float Size = 24.0f;
                constexpr float StarSize = 26.0f;
                constexpr float Gap = 5.0f;
                constexpr float Margin = 12.0f;

                const std::string time = FormatTime(seconds);
                float x = Layout::Width - Layout::Margin - MeasureWidth(m_handwriting, time, Size);
                WriteByHand(glm::vec2(x, y), time, Size, BrownInk);
                x -= Gap + StarSize * 0.5f;
                DrawStar(*m_list, m_view.Move(glm::vec2(x, y - Size * 0.34f)), StarSize, true, 0.0f);
                x -= Gap + StarSize * 0.5f + MeasureWidth(m_handwriting, "/", Size);
                WriteByHand(glm::vec2(x, y), "/", Size, BrownInk);

                return Layout::Width - Layout::Margin - x + Margin;
            }

            void DrawStars(const LevelResult& result, const Gameplay::LevelStars& won) const
            {
                constexpr float Size = 88.0f;
                constexpr float Pitch = 200.0f;
                constexpr float TextSize = 24.0f;
                constexpr float LineHeight = 29.0f;
                constexpr float PopTime = 0.45f;
                constexpr float PaleAlpha = 0.75f;

                struct Star
                {
                    bool isWon;
                    std::array<std::string, 2> lines;
                };

                const std::array stars{
                    Star{won.isFast, result.starSeconds.has_value()
                                         ? std::array<std::string, 2>{"Finished", std::format("within {}",
                                                                                              FormatTime(*result.starSeconds))}
                                         : std::array<std::string, 2>{"Finished", "quickly"}},
                    Star{won.isUntouched, {"Not hit", "once"}},
                    Star{won.isAdditionalDone, {"Additional", "mission"}},
                };
                for (std::size_t index = 0; index < stars.size(); ++index)
                {
                    const float age = m_age - m_schedule.stars - Schedule::StarPitch * static_cast<float>(index);
                    if (age <= 0.0f)
                        continue;

                    // Turns itself out of the paper, a little too large at first.
                    const float share = std::min(age / PopTime, 1.0f);
                    const float growth = Ease(age, PopTime) + 0.45f * std::sin(share * glm::pi<float>()) * share;
                    const float turn = glm::radians(-90.0f) * (1.0f - Ease(age, PopTime));
                    const glm::vec2 middle(Layout::Width * 0.5f + Pitch * (static_cast<float>(index) - 1.0f),
                                           m_layout->endTop + Size * 0.5f);
                    DrawStar(*m_list, m_view.Move(middle, growth, turn), Size, stars[index].isWon, Size * 0.17f);

                    const float alpha = share * (stars[index].isWon ? 1.0f : PaleAlpha);
                    float y = m_layout->endTop + Size + 28.0f;
                    for (const std::string& line : stars[index].lines)
                    {
                        WriteInMiddle(glm::vec2(middle.x, y), line, TextSize, BrownInk, alpha);
                        y += LineHeight;
                    }
                }
            }

            void DrawDefeat(std::span<const MissionState> missions) const
            {
                constexpr float Size = 33.0f;
                constexpr float TextTop = 74.0f;
                constexpr float LineHeight = 42.0f;
                constexpr float Time = 0.35f;

                const bool isMissionLost = std::ranges::any_of(
                    missions, [](const MissionState& mission)
                    { return !mission.isAdditional && mission.result == Gameplay::MissionResult::Failed; });
                const float alpha = Ease(m_age - m_schedule.stars, Time);
                const glm::vec2 place(Layout::Width * 0.5f, m_layout->endTop + TextTop);
                WriteInMiddle(place, isMissionLost ? "The mission has failed." : "Your tank was destroyed.", Size, DarkRedInk,
                              alpha);
                WriteInMiddle(place + glm::vec2(0.0f, LineHeight), "Try again!", Size, DarkRedInk, alpha);
            }

            void DrawStamp(bool isWon) const
            {
                constexpr float FallTime = 0.2f;
                constexpr float FallGrowth = 1.6f;
                constexpr glm::vec2 Middle(Layout::Width - 22.0f - StampSize.x * 0.5f, 97.0f);
                const float angle = glm::radians(8.0f);

                const float share = std::clamp((m_age - m_schedule.stamp + FallTime) / FallTime, 0.0f, 1.0f);
                if (share <= 0.0f)
                    return;

                // Written straight, and then turned around its middle.
                const View straight{.origin = m_view.Show(StampSize * 0.5f), .scale = m_view.scale};
                const View turned = m_view.Move(Middle, 1.0f + FallGrowth * (1.0f - share * share), angle);
                int firstVertex = m_list->VtxBuffer.Size;
                DrawInk(isWon);
                MoveDrawn(*m_list, firstVertex, straight, turned, share);
                if (share < 1.0f)
                    return; // Still in the air

                firstVertex = m_list->VtxBuffer.Size;
                const Gradient gradient(*m_list);
                DrawInkGaps(*m_list, m_view);
                MoveDrawn(*m_list, firstVertex, straight, turned, 1.0f);
                PaintLikePaper(gradient, m_view, glm::vec2(Layout::Width, m_layout->height));
            }

            // The stamp as it would be without a gap, with its corner at the origin.
            void DrawInk(bool isWon) const
            {
                constexpr glm::vec3 Green = FromBytes(23, 115, 58);
                constexpr glm::vec3 Red = FromBytes(184, 31, 22);
                constexpr float TitleRoom = 262.0f;
                constexpr float SmallSize = 17.0f;

                const ImU32 color = ToColor(isWon ? Green : Red, 0.94f);
                const auto frame = [&](float margin, float radius, float width)
                {
                    m_list->AddRect(ToVector(m_view.Show(glm::vec2(margin))), ToVector(m_view.Show(StampSize - margin)), color,
                                    radius * m_view.scale, ImDrawFlags_None, width * m_view.scale);
                };
                frame(8.0f, 13.0f, 8.0f);
                frame(19.0f, 6.0f, 3.0f);

                const auto write = [&](std::string_view text, float size, float y)
                {
                    const float width = MeasureWidth(m_numberFont, text, size);
                    Write(*m_list, m_view, m_numberFont, glm::vec2((StampSize.x - width) * 0.5f, y), text, size, color);
                };
                const std::string_view title = isWon ? "VICTORY" : "DEFEAT";
                write(title, std::min(TitleRoom / MeasureWidth(m_numberFont, title, 1.0f), 64.0f), 93.0f);
                write(isWon ? "MISSION ACCOMPLISHED" : "MISSION FAILED", SmallSize, 119.0f);

                constexpr float DecorationTop = 34.0f;
                for (const float side : {-1.0f, 1.0f})
                {
                    DrawStampStar(glm::vec2(StampSize.x * 0.5f + side * 30.0f, DecorationTop), 17.0f, color);
                    m_list->AddLine(ToVector(m_view.Show(glm::vec2(StampSize.x * 0.5f + side * 50.0f, DecorationTop))),
                                    ToVector(m_view.Show(glm::vec2(StampSize.x * 0.5f + side * 122.0f, DecorationTop))), color,
                                    4.0f * m_view.scale);
                }
                DrawStampStar(glm::vec2(StampSize.x * 0.5f, DecorationTop), 24.0f, color);
            }

            void DrawStampStar(glm::vec2 middle, float size, ImU32 color) const
            {
                std::vector<glm::vec2> corners;
                AddStarShape(corners, size);
                FillConcavePolygon(*m_list, m_view.Move(middle), corners, color);
            }

            static constexpr float StatisticSize = 31.0f;

            ImDrawList* m_list;
            View m_view;
            const Layout* m_layout;
            Schedule m_schedule;
            float m_age;
            Font m_handwriting;
            Font m_numberFont;
            int m_rowCount = 0;
        };

        // The sheet falls from above, goes a little too far and comes to rest.
        View PlaceSheet(glm::vec2 middle, glm::vec2 size, float scale, float age, float stampAge)
        {
            constexpr float FallTime = 0.5f;
            constexpr float RestTime = 0.25f;
            constexpr float TooFar = 18.0f;
            constexpr glm::vec2 StampPush(4.0f, 9.0f);
            constexpr float PushTime = 0.2f;
            const float startAngle = glm::radians(-9.0f);
            const float restAngle = glm::radians(-1.2f);

            const float fall = Ease(age, FallTime);
            const float rest = Ease(age - FallTime, RestTime);
            glm::vec2 shift(0.0f, glm::mix(-1.5f * size.y, TooFar, fall) - TooFar * rest);
            if (stampAge > 0.0f && stampAge < PushTime)
                shift += StampPush * std::sin(glm::pi<float>() * std::sqrt(stampAge / PushTime));

            View view{.scale = scale, .angle = glm::mix(startAngle, restAngle, fall)};
            view.origin = middle + shift * scale - view.Show(size * 0.5f);

            return view;
        }

        struct Button
        {
            ReportButton action;
            std::string_view text;
            bool isMain;      // With a color of its own
            bool isAvailable; // The others are pale and do nothing
        };

        struct ButtonState
        {
            bool isHovered = false;
            bool isClicked = false;
        };

        // The place is the upper left corner.
        ButtonState DrawButton(ImDrawList& list, const View& view, const Font& font, const Button& button, float width,
                               bool isWon, bool isReady)
        {
            constexpr float TextSize = 30.0f;
            constexpr float FrameWidth = 6.0f;
            constexpr float PaleAlpha = 0.55f;
            constexpr float HoverLift = 3.0f;

            const ImGuiIO& io = ImGui::GetIO();
            const glm::vec2 size(width, ButtonHeight);
            const glm::vec2 corner = view.origin;
            const glm::vec2 end = view.Show(size);
            const auto isInside = [&](const ImVec2& place)
            { return place.x >= corner.x && place.x < end.x && place.y >= corner.y && place.y < end.y; };
            const bool isHovered = button.isAvailable && isReady && !io.WantCaptureMouse && isInside(io.MousePos);
            const bool isPressed =
                isHovered && ImGui::IsMouseDown(ImGuiMouseButton_Left) && isInside(io.MouseClickedPos[ImGuiMouseButton_Left]);

            const int firstVertex = list.VtxBuffer.Size;
            DrawSoftShadow(list, view, glm::vec2(4.0f), size - 8.0f);
            FillRectangle(list, view, glm::vec2(0.0f), size, 12.0f, ToColor(White));
            const Gradient gradient(list);
            FillRectangle(list, view, glm::vec2(FrameWidth), size - 2.0f * FrameWidth, 7.0f, ToColor(White));
            const float light = isHovered && !isPressed ? 1.06f : 1.0f;
            const glm::vec3 top = !button.isMain ? FromBytes(238, 243, 248)
                                  : isWon        ? FromBytes(124, 200, 255)
                                                 : FromBytes(255, 154, 122);
            const glm::vec3 bottom = !button.isMain ? FromBytes(205, 215, 224)
                                     : isWon        ? FromBytes(23, 99, 224)
                                                    : FromBytes(239, 61, 34);
            gradient.Paint(corner, glm::min(top * light, glm::vec3(1.0f)), view.Show(glm::vec2(0.0f, size.y)),
                           glm::min(bottom * light, glm::vec3(1.0f)));
            Write(list, view, font,
                  glm::vec2((width - MeasureWidth(font, button.text, TextSize)) * 0.5f, size.y * 0.5f + 10.5f), button.text,
                  TextSize, ToColor(button.isMain ? White : FromBytes(18, 80, 192)));

            const float lift = isHovered && !isPressed ? -HoverLift : 0.0f;
            MoveDrawn(list, firstVertex, view, view.Move(glm::vec2(0.0f, lift)), button.isAvailable ? 1.0f : PaleAlpha);

            // When the finger leaves the mouse, or the shot would be the first thing in the new game. Both ends of the click
            // have to be on the button: nobody restarts by accident while firing.
            return ButtonState{.isHovered = isHovered,
                               .isClicked = isHovered && ImGui::IsMouseReleased(ImGuiMouseButton_Left) &&
                                            isInside(io.MouseClickedPos[ImGuiMouseButton_Left])};
        }

        // The middle is the one of the upper edge.
        void DrawButtons(ImDrawList& list, glm::vec2 middle, float scale, const Font& font, std::span<const Button> buttons,
                         bool isWon, float age, LevelReportState& state)
        {
            constexpr float Gap = 22.0f;
            constexpr float TextMargin = 36.0f;
            constexpr float Way = 50.0f;
            constexpr float TextSize = 30.0f;

            if (age <= 0.0f)
                return;

            std::vector<float> widths;
            float fullWidth = -Gap;
            for (const Button& button : buttons)
            {
                widths.push_back(MeasureWidth(font, button.text, TextSize) + 2.0f * TextMargin);
                fullWidth += widths.back() + Gap;
            }

            const float share = Ease(age, Schedule::ButtonTime);
            const int firstVertex = list.VtxBuffer.Size;
            View view{.origin = middle - glm::vec2(fullWidth * 0.5f * scale, 0.0f), .scale = scale};
            for (std::size_t index = 0; index < buttons.size(); ++index)
            {
                const ButtonState button =
                    DrawButton(list, view, font, buttons[index], widths[index], isWon, age >= Schedule::ButtonTime);
                if (button.isHovered)
                    state.hoveredButton = buttons[index].action;
                if (button.isClicked)
                    state.clickedButton = buttons[index].action;
                view = view.Move(glm::vec2(widths[index] + Gap, 0.0f));
            }
            MoveDrawn(list, firstVertex, View{}, View{.origin = glm::vec2(0.0f, Way * scale * (1.0f - share))}, share);
        }

        // The won stars that are there already.
        int CountShownStars(const LevelResult& result, std::span<const MissionState> missions, float starAge)
        {
            if (!result.isWon || starAge <= 0.0f)
                return 0;

            const Gameplay::LevelStars stars = Gameplay::FindStars(result, missions);
            const std::array<bool, 3> won{stars.isFast, stars.isUntouched, stars.isAdditionalDone}; // From left to right
            const std::size_t shownCount = std::min(static_cast<std::size_t>(starAge / Schedule::StarPitch) + 1, won.size());

            return static_cast<int>(std::ranges::count(won | std::views::take(shownCount), true));
        }
    }

    std::optional<float> FindLevelReportAge(const std::optional<LevelResult>& result, double levelTime)
    {
        constexpr double Delay = 2.0; // In seconds

        if (!result.has_value() || levelTime < result->time + Delay)
            return std::nullopt;

        return static_cast<float>(levelTime - result->time - Delay);
    }

    LevelReportState DrawLevelReport(const LevelResult& result, std::span<const MissionState> missions,
                                     std::string_view levelTitle, bool canContinue, float age, ImFont* handwriting,
                                     ImFont* numberFont)
    {
        constexpr float ScreenHeight = 1080.0f;
        constexpr float ScreenMargin = 40.0f;
        constexpr float ButtonGap = 20.0f;
        constexpr float ShadeTime = 0.6f;
        constexpr float HideTime = 0.3f; // Of the bars and the missions
        constexpr glm::vec3 DefeatShade = FromBytes(34, 6, 0);

        const Font noteFont = UseHandwriting(handwriting);
        const Font buttonFont = UseNumberFont(numberFont);
        const Layout layout = CreateLevelReportLayout(missions, [&](std::string_view text, float size)
                                                      { return MeasureWidth(noteFont, text, size); });
        const Schedule schedule = PlanSchedule(layout);
        const glm::vec2 screen(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);

        // A very long list of missions makes everything smaller.
        const float fullHeight = layout.height + ButtonGap + ButtonHeight;
        const float scale = CalculateScale() * std::min((ScreenHeight - 2.0f * ScreenMargin) / fullHeight, 1.0f);
        const float top = (screen.y - fullHeight * scale) * 0.5f;

        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        MoveDrawn(list, 0, View{}, View{}, std::max(1.0f - age / HideTime, 0.0f));
        DrawShade(list, screen, result.isWon ? Black : DefeatShade, std::min(age / ShadeTime, 1.0f));

        // In the corner of the screen first: Dear ImGui leaves out letters that are outside of it.
        const int firstVertex = list.VtxBuffer.Size;
        const View drawn{.scale = scale};
        SheetPainter(list, drawn, layout, schedule, age, noteFont, buttonFont).Draw(result, missions, levelTitle);
        const glm::vec2 size(Layout::Width, layout.height);
        MoveDrawn(list, firstVertex, drawn,
                  PlaceSheet(glm::vec2(screen.x * 0.5f, top + size.y * scale * 0.5f), size, scale, age, age - schedule.stamp),
                  1.0f);

        LevelReportState state{.stampAge = age - schedule.stamp,
                               .starCount = CountShownStars(result, missions, age - schedule.stars)};

        std::vector<Button> buttons{
            Button{.action = ReportButton::MainMenu, .text = "Main Menu", .isMain = false, .isAvailable = false},
            Button{.action = ReportButton::Restart, .text = "Restart", .isMain = !result.isWon, .isAvailable = true}};
        if (result.isWon)
            buttons.push_back(
                Button{.action = ReportButton::Continue, .text = "Continue", .isMain = true, .isAvailable = canContinue});
        DrawButtons(list, glm::vec2(screen.x * 0.5f, top + (layout.height + ButtonGap) * scale), scale, buttonFont, buttons,
                    result.isWon, age - schedule.buttons, state);

        return state;
    }

    LevelReportState DrawCampaignEnd(float age, ImFont* handwriting, ImFont* numberFont)
    {
        constexpr glm::vec2 Size(900.0f, 470.0f);
        constexpr float ButtonGap = 50.0f;
        constexpr float ButtonStart = 0.6f; // When the sheet lies still
        constexpr float TitleSize = 92.0f;
        constexpr float TitleLine = 190.0f;
        constexpr float TextSize = 38.0f;
        constexpr float TextLine = 290.0f;
        constexpr float LineHeight = 51.0f;
        constexpr std::string_view Title = "To be continued...";
        constexpr std::array<std::string_view, 2> Lines{"You have won all levels that are ready.",
                                                        "The next ones are on their way."};

        const Font noteFont = UseHandwriting(handwriting);
        const float scale = CalculateScale();
        const glm::vec2 screen(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
        const float top = (screen.y - (Size.y + ButtonGap + ButtonHeight) * scale) * 0.5f;

        // The report has darkened the game already.
        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        MoveDrawn(list, 0, View{}, View{}, 0.0f);
        DrawShade(list, screen, Black, 1.0f);

        // In the corner of the screen first, like the report.
        const int firstVertex = list.VtxBuffer.Size;
        const View drawn{.scale = scale};
        const auto findStart = [&](std::string_view text, float size)
        { return (Size.x - MeasureWidth(noteFont, text, size)) * 0.5f; };
        Clip::DrawBack(list, drawn);
        DrawPaper(list, drawn, Size);
        DrawPaperHeading(list, drawn, noteFont, glm::vec2(findStart(Title, TitleSize), TitleLine), Title, TitleSize,
                         DarkRedInk);
        float y = TextLine;
        for (const std::string_view line : Lines)
        {
            Write(list, drawn, noteFont, glm::vec2(findStart(line, TextSize), y), line, TextSize, ToColor(Ink));
            y += LineHeight;
        }
        Clip::DrawFront(list, drawn);
        MoveDrawn(list, firstVertex, drawn,
                  PlaceSheet(glm::vec2(screen.x * 0.5f, top + Size.y * scale * 0.5f), Size, scale, age, -1.0f), 1.0f);

        LevelReportState state;
        constexpr std::array Buttons{
            Button{.action = ReportButton::FirstLevel, .text = "Back to Level 1", .isMain = true, .isAvailable = true}};
        DrawButtons(list, glm::vec2(screen.x * 0.5f, top + (Size.y + ButtonGap) * scale), scale, UseNumberFont(numberFont),
                    Buttons, true, age - ButtonStart, state);

        return state;
    }
}
