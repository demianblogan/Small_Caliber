#include "UI/DeveloperConsole.h"

#include <imgui.h>

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <vector>

namespace SmallCaliber::UI
{
    namespace
    {
        // In percent.
        constexpr std::array ConsoleScales{75, 100, 125, 150, 200};

        void DrawScreenModeMenu(DisplaySettings& settings)
        {
            if (!ImGui::BeginMenu("Screen Mode"))
                return;

            for (std::size_t index = 0; index < Platform::ScreenModeNames.size(); ++index)
            {
                const auto mode = static_cast<Platform::ScreenMode>(index);
                if (ImGui::MenuItem(Platform::ScreenModeNames[index].data(), nullptr, settings.screenMode == mode))
                    settings.screenMode = mode;
            }

            ImGui::EndMenu();
        }

        void DrawResolutionMenu(DisplaySettings& settings, const Platform::DisplayResolutions& resolutions)
        {
            if (!ImGui::BeginMenu("Display Resolution"))
                return;

            const bool isWindowed = settings.screenMode == Platform::ScreenMode::Windowed;
            const std::vector<Platform::WindowSize>& available = isWindowed ? resolutions.windowed : resolutions.borderless;
            const Platform::WindowSize defaultSize = isWindowed ? resolutions.defaultWindowed : resolutions.screen;
            Platform::WindowSize& chosen = isWindowed ? settings.windowedResolution : settings.borderlessResolution;

            const Platform::WindowSize current = Platform::ChooseResolution(available, chosen, defaultSize);
            for (const Platform::WindowSize size : available)
            {
                const std::string name = std::format("{} x {}", size.width, size.height);
                if (ImGui::MenuItem(name.c_str(), nullptr, size == current))
                    chosen = size;
            }

            ImGui::EndMenu();
        }

        void DrawPerformanceMenu(DisplaySettings& settings)
        {
            if (!ImGui::BeginMenu("Show Performance"))
                return;

            for (std::size_t index = 0; index < PerformanceDisplayNames.size(); ++index)
            {
                const auto display = static_cast<PerformanceDisplay>(index);
                // data() ends with a zero here, because the names are string literals.
                if (ImGui::MenuItem(PerformanceDisplayNames[index].data(), nullptr, settings.performanceDisplay == display))
                    settings.performanceDisplay = display;
            }

            ImGui::EndMenu();
        }

        void DrawScaleMenu(DisplaySettings& settings)
        {
            if (!ImGui::BeginMenu("UI Scale"))
                return;

            for (const int scale : ConsoleScales)
            {
                const std::string name = std::format("{}%", scale);
                if (ImGui::MenuItem(name.c_str(), nullptr, settings.consoleScale == scale))
                    settings.consoleScale = scale;
            }

            ImGui::EndMenu();
        }

        void DrawDisplayMenu(DisplaySettings& settings, const Platform::DisplayResolutions& resolutions)
        {
            if (!ImGui::BeginMenu("Display"))
                return;

            DrawScreenModeMenu(settings);
            DrawResolutionMenu(settings, resolutions);
            DrawPerformanceMenu(settings);
            DrawScaleMenu(settings);

            ImGui::EndMenu();
        }
    }

    void DeveloperConsole::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    void DeveloperConsole::Draw(DisplaySettings& settings, const Platform::DisplayResolutions& resolutions) const
    {
        if (!m_isVisible || !ImGui::BeginMainMenuBar())
            return;

        DrawDisplayMenu(settings, resolutions);

        ImGui::EndMainMenuBar();
    }
}
