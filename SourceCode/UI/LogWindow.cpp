#include "UI/LogWindow.h"

#include <imgui.h>

#include <algorithm>
#include <deque>
#include <format>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace SmallCaliber::UI
{
    using namespace Core;

    namespace
    {
        // In the order of LogLevel.
        constexpr std::array<ImVec4, LogLevelNames.size()> LevelColors{
            ImVec4(0.60f, 0.60f, 0.60f, 1.0f), // Trace
            ImVec4(0.35f, 0.85f, 0.90f, 1.0f), // Debug
            ImVec4(0.45f, 0.85f, 0.40f, 1.0f), // Info
            ImVec4(1.00f, 0.80f, 0.25f, 1.0f), // Warning
            ImVec4(1.00f, 0.38f, 0.33f, 1.0f), // Error
            ImVec4(1.00f, 0.35f, 1.00f, 1.0f), // Critical
        };

        // The time and the module step back behind the message.
        constexpr ImVec4 DimmedColor(0.55f, 0.55f, 0.55f, 1.0f);
        constexpr ImVec4 MessageColor(0.90f, 0.90f, 0.88f, 1.0f);

        // Widths of the controls, in heights of the text.
        constexpr float FilterWidth = 8.0f;
        constexpr float SliderWidth = 7.0f;

        // The next control stays on the line if there is place for it. In a small window the tools take several lines.
        void ContinueLine(float width)
        {
            ImGui::SameLine(0.0f, ImGui::GetFontSize() * 1.5f);
            if (ImGui::GetContentRegionAvail().x < width)
                ImGui::NewLine();
        }

        float MeasureWithLabel(const char* label, float controlWidth)
        {
            return ImGui::CalcTextSize(label).x + ImGui::GetStyle().ItemSpacing.x + controlWidth * ImGui::GetFontSize();
        }

        // Dear ImGui writes labels on the right side. With several controls on a line, the left side is easier to read.
        void DrawLabel(const char* label, float controlWidth)
        {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(controlWidth * ImGui::GetFontSize());
        }

        std::string DescribeFilter(std::span<const std::string_view> names, std::span<const bool> hidden)
        {
            const auto shownCount = static_cast<std::size_t>(std::ranges::count(hidden, false));
            if (shownCount == names.size())
                return "All";
            if (shownCount == 0)
                return "None";
            if (shownCount == 1)
                return std::string(names[static_cast<std::size_t>(std::ranges::find(hidden, false) - hidden.begin())]);

            return std::format("{} of {}", shownCount, names.size());
        }

        // A list of check boxes that stays open while several of them are changed.
        void DrawFilter(const char* label, std::span<const std::string_view> names, std::span<bool> hidden)
        {
            DrawLabel(label, FilterWidth);

            // What follows "##" is not shown, but tells the lists apart.
            // The list is as tall as it needs to be, without a scroll bar.
            if (!ImGui::BeginCombo(std::format("##{}", label).c_str(), DescribeFilter(names, hidden).c_str(),
                                   ImGuiComboFlags_HeightLargest))
                return;

            bool areAllShown = std::ranges::none_of(hidden, std::identity{});
            if (ImGui::Checkbox("All", &areAllShown))
                std::ranges::fill(hidden, !areAllShown);
            ImGui::Separator();

            for (std::size_t index = 0; index < names.size(); ++index)
            {
                bool isShown = !hidden[index];
                // data() ends with a zero here, because the names are string literals.
                if (ImGui::Checkbox(names[index].data(), &isShown))
                    hidden[index] = !isShown;
            }

            ImGui::EndCombo();
        }

        void DrawPercentSlider(const char* label, int& value, int min, int max)
        {
            DrawLabel(label, SliderWidth);
            ImGui::SliderInt(std::format("##{}", label).c_str(), &value, min, max, "%d%%", ImGuiSliderFlags_AlwaysClamp);
        }

        void DrawTools(LogWindowSettings& settings, LogHistory& history)
        {
            DrawFilter("Levels", LogLevelNames, settings.hiddenLevels);
            ContinueLine(MeasureWithLabel("Modules", FilterWidth));
            DrawFilter("Modules", LogCategoryNames, settings.hiddenCategories);

            ContinueLine(MeasureWithLabel("Auto-scroll", 2.0f));
            ImGui::Checkbox("Auto-scroll", &settings.isAutoScrollOn);

            ContinueLine(MeasureWithLabel("Opacity", SliderWidth));
            DrawPercentSlider("Opacity", settings.opacity, LogWindowSettings::MinOpacity, LogWindowSettings::MaxOpacity);
            ContinueLine(MeasureWithLabel("Height", SliderWidth));
            DrawPercentSlider("Height", settings.height, LogWindowSettings::MinHeight, LogWindowSettings::MaxHeight);

            ContinueLine(MeasureWithLabel("Clear", 1.0f));
            if (ImGui::Button("Clear"))
                history.Clear();
        }

        // [12:03:41.512] [Renderer] [warning] Message
        void DrawEntry(const LogEntry& entry)
        {
            const ImVec4& levelColor = LevelColors[std::to_underlying(entry.level)];
            const bool isProblem = entry.level >= LogLevel::Warning;

            // "%s", because a message may contain a % itself.
            ImGui::TextColored(DimmedColor, "[%s] [%s] ", entry.time.c_str(),
                               LogCategoryNames[std::to_underlying(entry.category)].data());
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::TextColored(levelColor, "[%s] ", LogLevelNames[std::to_underlying(entry.level)].data());
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::TextColored(isProblem ? levelColor : MessageColor, "%s", entry.message.c_str());
        }
    }

    void LogWindow::Draw(LogWindowSettings& settings, LogHistory& history)
    {
        if (!settings.isVisible)
        {
            m_seenCount = 0; // Shows the newest lines when it is opened again
            return;
        }

        // The work area is the picture without the bar of the developer console.
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float height = viewport->WorkSize.y * static_cast<float>(settings.height) / 100.0f;
        ImGui::SetNextWindowPos(ImVec2(viewport->WorkPos.x, viewport->WorkPos.y + viewport->WorkSize.y - height));
        ImGui::SetNextWindowSize(ImVec2(viewport->WorkSize.x, height));
        ImGui::SetNextWindowBgAlpha(static_cast<float>(settings.opacity) / 100.0f);

        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f); // It lies at the edge of the screen
        const bool isSeen = ImGui::Begin("Console", nullptr, Flags);
        ImGui::PopStyleVar();
        if (isSeen)
        {
            DrawTools(settings, history);
            ImGui::Separator();
            DrawEntries(settings, history);
        }
        ImGui::End();
    }

    void LogWindow::DrawEntries(const LogWindowSettings& settings, const LogHistory& history)
    {
        // A long line brings a horizontal scroll bar, which covers the last lines only in the next frame.
        constexpr int ScrollFrames = 3;

        // Has a scroll bar of its own, so that the tools stay in place.
        if (ImGui::BeginChild("Entries", ImVec2(0.0f, 0.0f), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar))
        {
            history.Read(
                [this, &settings](const std::deque<LogEntry>& entries)
                {
                    m_shownEntries.clear();
                    for (std::size_t index = 0; index < entries.size(); ++index)
                        if (!settings.hiddenLevels[std::to_underlying(entries[index].level)] &&
                            !settings.hiddenCategories[std::to_underlying(entries[index].category)])
                            m_shownEntries.push_back(index);

                    // Of thousands of lines, only the visible ones are drawn.
                    ImGuiListClipper clipper;
                    clipper.Begin(static_cast<int>(m_shownEntries.size()));
                    while (clipper.Step())
                        for (int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row)
                            DrawEntry(entries[m_shownEntries[static_cast<std::size_t>(row)]]);
                });

            const std::uint64_t addedCount = history.GetAddedCount();
            if (addedCount != m_seenCount)
                m_framesToScroll = ScrollFrames;
            m_seenCount = addedCount;
            if (m_framesToScroll > 0)
            {
                --m_framesToScroll;
                if (settings.isAutoScrollOn)
                    ImGui::SetScrollHereY(1.0f);
            }
        }
        ImGui::EndChild();
    }
}
