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

namespace SmallCaliber::UI
{
    namespace
    {
        void DrawLine(const std::string& text)
        {
            ImGui::TextUnformatted(text.data(), text.data() + text.size());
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

    void PerformanceView::AddMeasurements(Core::Duration frameTime, Core::Duration processorTime,
                                          Core::Duration videoCardTime) noexcept
    {
        m_frameTimes.Add(frameTime);
        m_processorTimes.Add(processorTime);
        m_videoCardTimes.Add(videoCardTime);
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
                DrawLine(std::format("{:.0f} FPS", CalculateFPS(ConvertToMilliseconds(m_frameTimes.GetAverage()))));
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

        // Averages of the last seconds: numbers that change in every frame cannot be read.
        const float frameTime = ConvertToMilliseconds(m_frameTimes.GetAverage());
        DrawLine(std::format("FPS:   {:6.1f}", CalculateFPS(frameTime)));
        DrawLine(std::format("Frame: {:6.2f} ms", frameTime));
        DrawLine(std::format("CPU:   {:6.2f} ms", ConvertToMilliseconds(m_processorTimes.GetAverage())));
        DrawLine(std::format("GPU:   {:6.2f} ms", ConvertToMilliseconds(m_videoCardTimes.GetAverage())));
        DrawLine(std::format("Video memory: {} of {} MB", ConvertToMegabytes(statistics.usedVideoMemory),
                             ConvertToMegabytes(statistics.availableVideoMemory)));
        DrawGraph();
    }

    void PerformanceView::DrawGraph() const
    {
        // Two frames of a 60 Hz monitor high, so an ordinary frame is in the middle and a missed one at the top.
        const float longest = ConvertToMilliseconds(m_frameTimes.GetLongest());
        const float graphHeightInMilliseconds = std::max(2000.0f / 60.0f, longest);
        const std::string caption = std::format("longest frame {:.1f} ms", longest);
        const ImVec2 size(ImGui::GetFontSize() * 18.0f, ImGui::GetFontSize() * 4.0f);

        // The library only passes the pointer to our function, which does not change the history.
        void* history = const_cast<Core::DurationHistory*>(&m_frameTimes);
        ImGui::PlotLines("##FrameTimes", GetPointOfGraph, history, static_cast<int>(m_frameTimes.GetCount()), 0,
                         caption.c_str(), 0.0f, graphHeightInMilliseconds, size);
    }
}
