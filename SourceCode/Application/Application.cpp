#include "Application/Application.h"

#include "Core/Logging/Log.h"
#include "Core/Time/FrameTimer.h"

#include <thread>

namespace SmallCaliber
{
    using namespace Core;

    void Application::Run()
    {
        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has started");

        FrameTimer frameTimer(Clock::now());
        while (m_isRunning)
        {
            const Duration frameTime = frameTimer.StartFrame(Clock::now());

            ProcessEvents();

            const int tickCount = m_fixedTimestep.Advance(frameTime);
            for (int tick = 0; tick < tickCount; ++tick)
                FixedUpdate();

            Render();
        }

        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has ended: {} frames, {} ticks", m_frameCount,
                   m_tickCount);
    }

    void Application::ProcessEvents()
    {
        m_isRunning = Clock::now() < m_closeTime;
    }

    void Application::FixedUpdate()
    {
        ++m_tickCount;
    }

    void Application::Render()
    {
        ++m_frameCount;

        // TODO(Application): the screen limits the frame rate instead of a pause.
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
