#include "Platform/DebugInterface.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <format>
#include <utility>

namespace SmallCaliber::Platform
{
    std::expected<DebugInterface, std::string> DebugInterface::Create(const Window& window)
    {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        // By default the library writes the places of its windows into the current directory.
        ImGui::GetIO().IniFilename = nullptr;

        // On a screen with a scale of 150% everything is 1.5 times larger, as in other programs.
        const float scale = SDL_GetWindowDisplayScale(window.GetSDLWindow());
        if (scale > 0.0f)
        {
            ImGuiStyle& style = ImGui::GetStyle();
            style.ScaleAllSizes(scale);
            style.FontScaleDpi = scale;
        }

        if (!ImGui_ImplSDL3_InitForD3D(window.GetSDLWindow()))
        {
            ImGui::DestroyContext();
            return std::unexpected("Dear ImGui could not be connected to the window");
        }

        return DebugInterface();
    }

    DebugInterface::DebugInterface(DebugInterface&& other) noexcept
        : m_isRunning(std::exchange(other.m_isRunning, false))
    {}

    DebugInterface& DebugInterface::operator=(DebugInterface&& other) noexcept
    {
        // The other object takes over what this one had and stops it, if needed, in its destructor.
        std::swap(m_isRunning, other.m_isRunning);

        return *this;
    }

    DebugInterface::~DebugInterface()
    {
        if (!m_isRunning)
            return;

        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
    }

    void DebugInterface::StartFrame()
    {
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
    }
}
