#include "UI/PerformanceView.h"

#include "Core/BuildConfiguration.h"
#include "Core/Version.h"

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <utility>

namespace SmallCaliber::UI
{
    namespace
    {
        void DrawLine(const std::string& text)
        {
            ImGui::TextUnformatted(text.data(), text.data() + text.size());
        }

        // The window is as wide as the graph, in heights of the text.
        constexpr float Width = 18.0f;

        // The numbers end below each other, although the digits are not equally wide.
        void DrawRow(const std::string& name, const std::string& value)
        {
            const float end = ImGui::GetCursorPosX() + ImGui::GetFontSize() * Width;
            DrawLine(name);
            ImGui::SameLine(end - ImGui::CalcTextSize(value.c_str()).x);
            DrawLine(value);
        }

        float ConvertToMilliseconds(Core::Duration duration)
        {
            return std::chrono::duration<float, std::milli>(duration).count();
        }

        float CalculateFPS(float frameTimeInMilliseconds)
        {
            return frameTimeInMilliseconds > 0.0f ? 1000.0f / frameTimeInMilliseconds : 0.0f;
        }

        std::uint64_t ConvertToMegabytes(std::uint64_t bytes)
        {
            return bytes / (1024 * 1024);
        }

        // The library calls this for every point of the graph.
        float GetPointOfGraph(void* history, int index)
        {
            return ConvertToMilliseconds(
                static_cast<const Core::DurationHistory*>(history)->Get(static_cast<std::size_t>(index)));
        }
    }

    void PerformanceView::AddMeasurements(Core::Duration frameTime, Core::Duration processorTime, Core::Duration videoCardTime,
                                          std::span<const Renderer::PassTime> passes)
    {
        m_history.Add(frameTime);

        m_sums.frame += frameTime;
        m_sums.processor += processorTime;
        m_sums.videoCard += videoCardTime;
        Renderer::AddPassTimes(m_sums.passes, passes);
        ++m_sumCount;

        constexpr Core::Duration AveragingTime = std::chrono::milliseconds(500);
        if (m_sums.frame < AveragingTime)
            return;

        m_averages = FrameTimes{
            .frame = m_sums.frame / m_sumCount,
            .processor = m_sums.processor / m_sumCount,
            .videoCard = m_sums.videoCard / m_sumCount,
            .passes = Renderer::CalculateAverages(std::move(m_sums.passes), m_sumCount),
        };
        m_sums = FrameTimes{};
        m_sumCount = 0;
    }

    void PerformanceView::Draw(PerformanceDisplay display, Platform::WindowSize pictureSize,
                               const Renderer::FrameStatistics& statistics) const
    {
        if (display == PerformanceDisplay::Off)
            return;

        // The work area is the picture without the bar of the console, so the bar does not cover the numbers.
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        const float margin = ImGui::GetFontSize() * 0.5f;
        const ImVec2 topRightCorner(viewport->WorkPos.x + viewport->WorkSize.x - margin, viewport->WorkPos.y + margin);
        ImGui::SetNextWindowPos(topRightCorner, ImGuiCond_Always, ImVec2(1.0f, 0.0f));
        ImGui::SetNextWindowBgAlpha(0.7f);

        constexpr ImGuiWindowFlags Flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                           ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing |
                                           ImGuiWindowFlags_NoSavedSettings;
        if (ImGui::Begin("Performance", nullptr, Flags))
        {
            if (display == PerformanceDisplay::FPSOnly)
                DrawLine(std::format("{:.0f} FPS", CalculateFPS(ConvertToMilliseconds(m_averages.frame))));
            else
                DrawDetails(pictureSize, statistics);
        }
        ImGui::End();
    }

    void PerformanceView::DrawDetails(Platform::WindowSize pictureSize, const Renderer::FrameStatistics& statistics) const
    {
        DrawLine(std::format("Small Caliber {} ({})", Core::GetGameVersionString(), Core::IsDebugBuild ? "Debug" : "Release"));
        DrawLine(std::format("Picture: {} x {}", pictureSize.width, pictureSize.height));
        ImGui::Separator();

        const float frameTime = ConvertToMilliseconds(m_averages.frame);
        DrawRow("FPS", std::format("{:.1f}", CalculateFPS(frameTime)));
        DrawRow("Frame", std::format("{:.2f} ms", frameTime));
        DrawRow("CPU", std::format("{:.2f} ms", ConvertToMilliseconds(m_averages.processor)));
        DrawRow("GPU", std::format("{:.2f} ms", ConvertToMilliseconds(m_averages.videoCard)));
        for (const Renderer::PassTime& pass : m_averages.passes)
            DrawRow(std::format("    {}", pass.name), std::format("{:.2f} ms", ConvertToMilliseconds(pass.time)));
        DrawLine(std::format("Video memory: {} of {} MB", ConvertToMegabytes(statistics.usedVideoMemory),
                             ConvertToMegabytes(statistics.availableVideoMemory)));
        DrawGraph();
    }

    void PerformanceView::DrawGraph() const
    {
        // Two frames of a 60 Hz monitor high, so an ordinary frame is in the middle and a missed one at the top.
        const float longest = ConvertToMilliseconds(m_history.GetLongest());
        const float graphHeightInMilliseconds = std::max(2000.0f / 60.0f, longest);
        const std::string caption = std::format("longest frame {:.1f} ms", longest);
        const ImVec2 size(ImGui::GetFontSize() * Width, ImGui::GetFontSize() * 4.0f);

        // The library only passes the pointer to our function, which does not change the history.
        void* history = const_cast<Core::DurationHistory*>(&m_history);
        ImGui::PlotLines("##FrameTimes", GetPointOfGraph, history, static_cast<int>(m_history.GetCount()), 0, caption.c_str(),
                         0.0f, graphHeightInMilliseconds, size);
    }
}
