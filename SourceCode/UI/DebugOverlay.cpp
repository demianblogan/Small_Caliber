#include "UI/DebugOverlay.h"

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

    void DebugOverlay::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    void DebugOverlay::AddMeasurements(Core::Duration frameTime, Core::Duration processorTime,
                                       Core::Duration videoCardTime) noexcept
    {
        m_frameTimes.Add(frameTime);
        m_processorTimes.Add(processorTime);
        m_videoCardTimes.Add(videoCardTime);
    }

    void DebugOverlay::Draw(const DebugInformation& information) const
    {
        if (!m_isVisible)
            return;

        // Only the first time: after that it stays where it was moved to.
        const float margin = ImGui::GetFontSize();
        ImGui::SetNextWindowPos(ImVec2(margin, margin), ImGuiCond_FirstUseEver);

        // End() is needed even if Begin() says that the window is collapsed.
        if (ImGui::Begin("Debug (F1)", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
        {
            DrawLine(
                std::format("Small Caliber {} ({})", Core::GetGameVersionString(), Core::IsDebugBuild ? "Debug" : "Release"));
            DrawLine(std::format("Picture: {} x {}", information.windowSize.width, information.windowSize.height));

            DrawPerformance(information.renderer);

            ImGui::SeparatorText("Input");
            const Input::TankControls& controls = information.tankControls;
            DrawLine(std::format("Move: {:5.2f}, {:5.2f}", controls.moveDirection.x, controls.moveDirection.y));
            DrawLine(std::format("Aim:  {:5.0f}, {:5.0f}", controls.aimPosition.x, controls.aimPosition.y));
            DrawLine(std::format("Fire: {}", controls.isFiring ? "yes" : "no"));
        }
        ImGui::End();
    }

    void DebugOverlay::DrawPerformance(const Renderer::FrameStatistics& statistics) const
    {
        ImGui::SeparatorText("Performance");

        // Averages of the last seconds: numbers that change in every frame cannot be read.
        const float frameTime = ConvertToMilliseconds(m_frameTimes.GetAverage());
        DrawLine(std::format("FPS:   {:6.1f}", frameTime > 0.0f ? 1000.0f / frameTime : 0.0f));
        DrawLine(std::format("Frame: {:6.2f} ms", frameTime));
        DrawLine(std::format("CPU:   {:6.2f} ms", ConvertToMilliseconds(m_processorTimes.GetAverage())));
        DrawLine(std::format("GPU:   {:6.2f} ms", ConvertToMilliseconds(m_videoCardTimes.GetAverage())));
        DrawLine(std::format("Video memory: {} of {} MB", ConvertToMegabytes(statistics.usedVideoMemory),
                             ConvertToMegabytes(statistics.availableVideoMemory)));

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
