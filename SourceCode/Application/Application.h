#pragma once

#include "Core/Time/FixedTimestep.h"
#include "Input/Binding.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Input/TankControls.h"
#include "Platform/DebugInterface.h"
#include "Platform/SDLLibrary.h"
#include "Platform/Window.h"
#include "Renderer/RenderSystem.h"
#include "UI/DebugOverlay.h"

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

        Application(Platform::SDLLibrary SDLLibrary, Platform::Window window, Platform::DebugInterface debugInterface,
                    Renderer::RenderSystem renderSystem);

        // One step of the simulation. All steps have the same length.
        void FixedUpdate();

        // Shows and hides the overlay and fills it.
        void UpdateDebugOverlay();

        // Destroyed from the last to the first: the renderer, then what it draws into, then SDL.
        Platform::SDLLibrary m_SDLLibrary;
        Platform::Window m_window;
        Platform::DebugInterface m_debugInterface;
        Renderer::RenderSystem m_renderSystem;

        Input::InputDevices m_inputDevices;
        Input::TankBindings m_tankBindings;
        Input::TankControls m_tankControls;

        UI::DebugOverlay m_debugOverlay;
        Input::Binding m_debugOverlayBinding{.primary = Input::Key::F1};
        Input::PressDetector m_debugOverlayPress;

        Core::FixedTimestep m_fixedTimestep{TicksPerSecond};
        std::uint64_t m_tickCount = 0;
        std::uint64_t m_frameCount = 0;
    };
}
