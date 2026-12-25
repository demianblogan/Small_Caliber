#include "Application/Application.h"

#include "Core/Logging/Log.h"
#include "Core/Time/FrameTimer.h"

#include <utility>

namespace SmallCaliber
{
    using namespace Core;

    std::expected<Application, std::string> Application::Create()
    {
        std::expected<Platform::SDLLibrary, std::string> SDLLibrary = Platform::SDLLibrary::Create();
        if (!SDLLibrary.has_value())
            return std::unexpected(SDLLibrary.error());

        std::expected<Platform::Window, std::string> window = Platform::Window::Create("Small Caliber");
        if (!window.has_value())
            return std::unexpected(window.error());

        std::expected<Platform::DebugInterface, std::string> debugInterface = Platform::DebugInterface::Create(*window);
        if (!debugInterface.has_value())
            return std::unexpected(debugInterface.error());

        std::expected<Renderer::RenderSystem, std::string> renderSystem = Renderer::RenderSystem::Create(*window);
        if (!renderSystem.has_value())
            return std::unexpected(renderSystem.error());

        return Application(std::move(*SDLLibrary), std::move(*window), std::move(*debugInterface), std::move(*renderSystem));
    }

    Application::Application(Platform::SDLLibrary SDLLibrary, Platform::Window window, Platform::DebugInterface debugInterface,
                             Renderer::RenderSystem renderSystem)
        : m_SDLLibrary(std::move(SDLLibrary))
        , m_window(std::move(window))
        , m_debugInterface(std::move(debugInterface))
        , m_renderSystem(std::move(renderSystem))
    {}

    std::expected<void, std::string> Application::Run()
    {
        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has started");

        FrameTimer frameTimer(Clock::now());
        while (!m_window.IsCloseRequested())
        {
            m_renderSystem.WaitForNextFrame();
            const Duration frameTime = frameTimer.StartFrame(Clock::now());

            m_window.ProcessEvents(m_inputDevices);
            // After the events: while the window is minimized or dragged, their processing waits for a long time.
            const TimePoint workStart = Clock::now();
            m_debugInterface.StartFrame(m_window, static_cast<float>(m_displaySettings.consoleScale) / 100.0f);

            const int tickCount = m_fixedTimestep.Advance(frameTime);
            for (int tick = 0; tick < tickCount; ++tick)
                FixedUpdate();

            UpdateInterface();

            if (const auto drawn = m_renderSystem.DrawFrame(m_window.GetSizeInPixels()); !drawn.has_value())
                return drawn;

            const Renderer::FrameStatistics statistics = m_renderSystem.GetStatistics();
            const Duration processorTime = Clock::now() - workStart - statistics.waitingTime;
            m_performanceView.AddMeasurements(frameTime, processorTime, statistics.videoCardTime);

            ++m_frameCount;
        }

        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has ended: {} frames, {} ticks", m_frameCount,
                   m_tickCount);

        return {};
    }

    void Application::FixedUpdate()
    {
        const Input::TankControls controls = Input::ReadTankControls(m_inputDevices, m_tankBindings);

        // TODO(Application): the controls drive a tank instead of being written to the log.
        if (controls.moveDirection != m_tankControls.moveDirection || controls.isFiring != m_tankControls.isFiring)
            Log::Write(LogCategory::Input, LogLevel::Debug, "Move ({:.2f}, {:.2f}), aim ({:.0f}, {:.0f}){}",
                       controls.moveDirection.x, controls.moveDirection.y, controls.aimPosition.x, controls.aimPosition.y,
                       controls.isFiring ? ", fire" : "");

        m_tankControls = controls;
        ++m_tickCount;
    }

    void Application::UpdateInterface()
    {
        if (m_consolePress.Update(m_inputDevices.IsHeld(m_consoleBinding)))
            m_console.Toggle();

        m_console.Draw(m_displaySettings);
        m_performanceView.Draw(m_displaySettings.performanceDisplay, m_window.GetSizeInPixels(),
                               m_renderSystem.GetStatistics());
    }
}
