#pragma once

#include "Application/LaunchOptions.h"
#include "Core/Time/FixedTimestep.h"
#include "Core/Time/FrameLimiter.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/TankBalance.h"
#include "Input/Binding.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Input/TankControls.h"
#include "Platform/DebugInterface.h"
#include "Platform/SDLLibrary.h"
#include "Platform/Window.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "UI/DeveloperConsole.h"
#include "UI/DisplaySettings.h"
#include "UI/PerformanceView.h"
#include "UI/SettingsFile.h"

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
        [[nodiscard]] static std::expected<Application, std::string> Create(const LaunchOptions& options);

        // Returns when the game is closed, or a message for the player if it cannot go on.
        [[nodiscard]] std::expected<void, std::string> Run();

    private:
        static constexpr int TicksPerSecond = 60;

        Application(UI::SettingsFile settingsFile, const UI::DisplaySettings& displaySettings, Platform::SDLLibrary SDLLibrary,
                    Platform::Window window, Platform::DebugInterface debugInterface, Renderer::RenderSystem renderSystem,
                    Gameplay::TankBalanceFile balanceFile, Gameplay::GameSession gameSession);

        // One step of the simulation. All steps have the same length. The aspect ratio of the picture is width / height.
        void FixedUpdate(float aspectRatio);

        // Passes the settings on to the window. Returns the size of the picture that they ask for.
        [[nodiscard]] Platform::WindowSize ApplyDisplaySettings();

        // Shows and hides the developer console and draws everything that lies over the game.
        void UpdateInterface(Platform::WindowSize pictureSize);

        UI::SettingsFile m_settingsFile;
        UI::DisplaySettings m_displaySettings;

        // Destroyed from the last to the first: the renderer, then what it draws into, then SDL.
        Platform::SDLLibrary m_SDLLibrary;
        Platform::Window m_window;
        Platform::DebugInterface m_debugInterface;
        Renderer::RenderSystem m_renderSystem;

        Gameplay::TankBalanceFile m_balanceFile;
        Gameplay::TankBalance m_balance;
        Gameplay::GameSession m_gameSession;
        Renderer::Scene m_scene; // Kept between frames, so that the memory of its lists is used again

        Input::InputDevices m_inputDevices;
        Input::TankBindings m_tankBindings;

        UI::PerformanceView m_performanceView;
        UI::DeveloperConsole m_console;
        Input::Binding m_consoleBinding{.primary = Input::Key::F1};
        Input::PressDetector m_consolePress;

        Core::FrameLimiter m_frameLimiter;
        Core::FixedTimestep m_fixedTimestep{TicksPerSecond};
        std::uint64_t m_tickCount = 0;
        std::uint64_t m_frameCount = 0;
    };
}
