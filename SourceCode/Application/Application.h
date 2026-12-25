#pragma once

#include "Core/Time/FixedTimestep.h"
#include "Input/InputDevices.h"
#include "Input/TankControls.h"
#include "Platform/SDLLibrary.h"
#include "Platform/Window.h"
#include "Renderer/RenderSystem.h"

#include <cstdint>
#include <expected>
#include <string>

namespace SmallCaliber
{
    // Owns everything in the game and runs the main loop.
    class Application
    {
    public:
        // Returns a message for the player if the game cannot start.
        [[nodiscard]] static std::expected<Application, std::string> Create();

        // Returns when the game is closed, or a message for the player if it cannot go on.
        [[nodiscard]] std::expected<void, std::string> Run();

    private:
        static constexpr int TicksPerSecond = 60;

        Application(Platform::SDLLibrary SDLLibrary, Platform::Window window, Renderer::RenderSystem renderSystem);

        // One step of the simulation. All steps have the same length.
        void FixedUpdate();

        // Destroyed from the last to the first: the renderer, then its window, then SDL.
        Platform::SDLLibrary m_SDLLibrary;
        Platform::Window m_window;
        Renderer::RenderSystem m_renderSystem;

        Input::InputDevices m_inputDevices;
        Input::TankBindings m_tankBindings;
        Input::TankControls m_tankControls;

        Core::FixedTimestep m_fixedTimestep{TicksPerSecond};
        std::uint64_t m_tickCount = 0;
        std::uint64_t m_frameCount = 0;
    };
}
