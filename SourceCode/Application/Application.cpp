#include "Application/Application.h"

#include "Core/Files/ProjectDirectory.h"
#include "Core/Logging/Log.h"
#include "Core/Profiling/Profiler.h"
#include "Core/Time/FrameTimer.h"
#include "Gameplay/HeavyScene.h"
#include "Gameplay/LevelFile.h"
#include "Platform/ExecutableDirectory.h"
#include "Platform/ProcessorName.h"
#include "Platform/Sleep.h"
#include "Platform/UserDirectory.h"

#include <glm/vec2.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <utility>

namespace SmallCaliber
{
    using namespace Core;

    namespace
    {
        std::filesystem::path FindSettingsFile(const LaunchOptions& options)
        {
            // The settings of the player are neither used nor changed then.
            if (options.isMeasuring)
                return {};

            if (!options.settingsPath.empty())
                return options.settingsPath;

            const std::filesystem::path directory = Platform::GetUserDirectory();

            return directory.empty() ? directory : directory / "Settings.json";
        }

        Gameplay::TankBalanceFile FindBalanceFile()
        {
            const std::filesystem::path relativePath = std::filesystem::path("Assets") / "Balance" / "Tanks.json";
            const std::filesystem::path gameDirectory = Platform::GetExecutableDirectory();
            const std::filesystem::path projectDirectory = FindProjectDirectory(gameDirectory);

            return Gameplay::TankBalanceFile(gameDirectory / relativePath, projectDirectory.empty()
                                                                               ? std::filesystem::path()
                                                                               : projectDirectory / relativePath);
        }

        // Width / height. A minimized window has no size, but its picture still needs a shape.
        float CalculateAspectRatio(Platform::WindowSize size)
        {
            return static_cast<float>(std::max(size.width, 1)) / static_cast<float>(std::max(size.height, 1));
        }
    }

    std::expected<Application, std::string> Application::Create(const LaunchOptions& options, LogHistory& logHistory)
    {
        UI::SettingsFile settingsFile(FindSettingsFile(options));
        const UI::Settings settings = settingsFile.Load();

        std::expected<Platform::SDLLibrary, std::string> SDLLibrary = Platform::SDLLibrary::Create();
        if (!SDLLibrary.has_value())
            return std::unexpected(SDLLibrary.error());

        std::expected<Platform::Window, std::string> window =
            Platform::Window::Create("Small Caliber", settings.display.screenMode, settings.display.windowedResolution);
        if (!window.has_value())
            return std::unexpected(window.error());

        std::expected<Platform::DebugInterface, std::string> debugInterface = Platform::DebugInterface::Create(*window);
        if (!debugInterface.has_value())
            return std::unexpected(debugInterface.error());

        std::expected<Renderer::RenderSystem, std::string> renderSystem = Renderer::RenderSystem::Create(*window);
        if (!renderSystem.has_value())
            return std::unexpected(renderSystem.error());

        std::expected<Gameplay::Level, std::string> level =
            Gameplay::LoadLevel(Platform::GetExecutableDirectory() / "Assets" / "Levels" / options.levelName / "Level.json");
        if (!level.has_value())
            return std::unexpected(level.error());

        if (options.isSceneHeavy)
            level = Gameplay::CreateHeavyScene(std::move(*level));

        std::expected<Gameplay::GameSession, std::string> gameSession = Gameplay::GameSession::Create(
            *renderSystem, *level, CalculateAspectRatio(window->GetSizeInPixels()), options.isSceneHeavy);
        if (!gameSession.has_value())
            return std::unexpected(gameSession.error());

        std::optional<MeasuringRun> measuringRun;
        if (options.isMeasuring)
            measuringRun.emplace(Platform::GetExecutableDirectory() /
                                     (options.isSceneHeavy ? "MeasurementOfHeavyScene" : "Measurement"),
                                 MeasuredComputer{.videoCard = renderSystem->GetVideoCardDescription(),
                                                  .processor = Platform::GetProcessorName()},
                                 CreateMeasuringSteps());

        return Application(logHistory, std::move(settingsFile), settings, std::move(*SDLLibrary), std::move(*window),
                           std::move(*debugInterface), std::move(*renderSystem), FindBalanceFile(), std::move(*gameSession),
                           std::move(measuringRun));
    }

    Application::Application(LogHistory& logHistory, UI::SettingsFile settingsFile, const UI::Settings& settings,
                             Platform::SDLLibrary SDLLibrary, Platform::Window window, Platform::DebugInterface debugInterface,
                             Renderer::RenderSystem renderSystem, Gameplay::TankBalanceFile balanceFile,
                             Gameplay::GameSession gameSession, std::optional<MeasuringRun> measuringRun)
        : m_logHistory(&logHistory)
        , m_settingsFile(std::move(settingsFile))
        , m_settings(settings)
        , m_SDLLibrary(std::move(SDLLibrary))
        , m_window(std::move(window))
        , m_debugInterface(std::move(debugInterface))
        , m_renderSystem(std::move(renderSystem))
        , m_balanceFile(std::move(balanceFile))
        , m_balance(m_balanceFile.Load())
        , m_gameSession(std::move(gameSession))
        , m_light(m_gameSession.GetLevelLight())
        , m_measuringRun(std::move(measuringRun))
    {}

    std::expected<void, std::string> Application::Run()
    {
        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has started");

        FrameTimer frameTimer(Clock::now());
        while (!m_window.IsCloseRequested() && !(m_measuringRun.has_value() && m_measuringRun->IsFinished()))
        {
            m_renderSystem.WaitForNextFrame();
            Platform::SleepPrecisely(m_frameLimiter.PlanFrame(Clock::now(), UI::GetUsedFPSLimit(m_settings.display)));
            const Duration frameTime = frameTimer.StartFrame(Clock::now());

            m_window.ProcessEvents(m_inputDevices, m_gamepads);
            // After the events: while the window is minimized or dragged, their processing waits for a long time.
            const TimePoint workStart = Clock::now();
            const Platform::WindowSize pictureSize = ApplyDisplaySettings();
            m_debugInterface.StartFrame(m_window, pictureSize, static_cast<float>(m_settings.display.consoleScale) / 100.0f);

            m_gameSession.SetBalance(m_balance); // The developer console may have changed it
            const float aspectRatio = CalculateAspectRatio(pictureSize);
            if (m_measuringRun.has_value())
                PrepareMeasuredFrame(aspectRatio);
            else
                m_gameSession.SetControls(ReadControls());
            const int tickCount = m_fixedTimestep.Advance(frameTime);
            for (int tick = 0; tick < tickCount; ++tick)
                FixedUpdate(aspectRatio);

            m_gameSession.SetAimSettings(m_settings.gameplay.aim);
            m_gameSession.SetTapeVisibility(m_settings.gameplay.isTapeAlwaysVisible ? Gameplay::TapeVisibility::Always
                                                                                    : Gameplay::TapeVisibility::NearPlayers);
            m_gameSession.UpdateScene(m_scene, aspectRatio, m_fixedTimestep.GetInterpolationFactor());

            m_scene.light = m_light;
            m_scene.lighting = m_settings.lighting;
            m_scene.antiAliasing = m_settings.graphics.antiAliasing;
            m_scene.FSRQuality = m_settings.graphics.FSRQuality;
            m_scene.DLSSQuality = m_settings.graphics.DLSSQuality;
            m_scene.isGrassVolumetric = m_settings.graphics.isGrassVolumetric;
            m_scene.postEffects = m_settings.postEffects;

            if (m_measuringRun.has_value())
            {
                if (std::optional<std::filesystem::path> path = m_measuringRun->TakePicturePath(); path.has_value())
                    m_renderSystem.SavePictureOfNextFrame(std::move(*path));
            }
            else
                UpdateInterface(pictureSize);
            UpdatePointer();
            if (!m_console.IsChanging())
                m_settingsFile.SaveIfChanged(m_settings);

            if (const auto drawn = m_renderSystem.DrawFrame(m_scene, pictureSize, m_settings.display.isVSyncOn);
                !drawn.has_value())
                return drawn;

            const Renderer::FrameStatistics statistics = m_renderSystem.GetStatistics();
            const Duration processorTime = Clock::now() - workStart - statistics.waitingTime;
            m_performanceView.AddMeasurements(frameTime, processorTime, statistics.videoCardTime,
                                              m_renderSystem.GetPassTimes());
            if (m_measuringRun.has_value())
                FinishMeasuredFrame(
                    FrameMeasurement{.frame = frameTime, .processor = processorTime, .videoCard = statistics.videoCardTime},
                    pictureSize);

            ++m_frameCount;
            PROFILE_FRAME();
        }

        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has ended: {} frames, {} ticks", m_frameCount,
                   m_tickCount);

        return {};
    }

    Input::TankControls Application::ReadControls()
    {
        const Input::DeadZones deadZones = UI::GetDeadZones(m_settings.controls);
        m_deviceSelector.Update(m_inputDevices, deadZones);
        if (m_deviceSelector.GetDevice() == Input::Device::Gamepad)
            return Input::ReadGamepadControls(m_inputDevices, m_tankBindings, deadZones);

        const Platform::WindowSize size = m_window.GetSizeInPixels();

        return Input::ReadTankControls(m_inputDevices, m_tankBindings, glm::vec2(size.width, size.height));
    }

    void Application::PrepareMeasuredFrame(float aspectRatio)
    {
        const MeasuringStep& step = m_measuringRun->GetStep();
        m_settings.display.isVSyncOn = false;
        m_settings.graphics.antiAliasing = step.antiAliasing;
        m_settings.graphics.FSRQuality = step.FSRQuality;
        m_settings.graphics.DLSSQuality = step.DLSSQuality;

        if (m_measuringRun->TakeStepStart())
        {
            Log::Write(LogCategory::Core, LogLevel::Info, "Measuring: {}", step.name);
            m_gameSession.Restart(aspectRatio);
        }
    }

    void Application::FinishMeasuredFrame(const FrameMeasurement& measurement, Platform::WindowSize pictureSize)
    {
        m_measuringRun->FinishFrame(MeasuringRun::FrameResult{
            .measurement = measurement,
            .passes = m_renderSystem.GetPassTimes(),
            .usedVideoMemory = m_renderSystem.GetStatistics().usedVideoMemory,
            .pictureSize = pictureSize,
            .isModeAvailable = m_renderSystem.GetAntiAliasingSupport().IsAvailable(m_settings.graphics.antiAliasing),
            .isFocused = m_window.HasFocus(),
        });
    }

    void Application::FixedUpdate(float aspectRatio)
    {
        // In every tick and not in every frame: the tank then drives the same way at any frame rate.
        if (m_measuringRun.has_value())
        {
            m_gameSession.SetControls(m_measuringRun->GetControls());
            m_measuringRun->FinishTick();
        }

        const float seconds = std::chrono::duration<float>(m_fixedTimestep.GetTickDuration()).count();
        m_gameSession.FixedUpdate(aspectRatio, seconds);
        ++m_tickCount;
    }

    Platform::WindowSize Application::ApplyDisplaySettings()
    {
        using Platform::ScreenMode;

        ScreenMode& mode = m_settings.display.screenMode;
        if (m_window.TakeScreenModeToggle())
            mode = mode == ScreenMode::Windowed ? ScreenMode::Borderless : ScreenMode::Windowed;

        const Platform::DisplayResolutions& resolutions = m_window.GetDisplayResolutions();
        m_window.SetScreenMode(mode, Platform::ChooseResolution(resolutions.windowed, m_settings.display.windowedResolution,
                                                                resolutions.defaultWindowed));

        return mode == ScreenMode::Windowed ? m_window.GetSizeInPixels() : resolutions.screen;
    }

    void Application::UpdatePointer()
    {
        m_window.KeepPointerInside(!m_console.IsVisible());
        if (m_window.HasFocus())
            m_debugInterface.HidePointer();
    }

    void Application::UpdateInterface(Platform::WindowSize pictureSize)
    {
        PROFILE_ZONE("Update interface");

        if (m_consolePress.Update(m_inputDevices.IsHeld(m_consoleBinding)))
            m_console.Toggle();
        if (m_logWindowPress.Update(m_inputDevices.IsHeld(m_logWindowBinding)))
            m_settings.logWindow.isVisible = !m_settings.logWindow.isVisible;

        m_console.Draw(m_settings, m_window.GetDisplayResolutions(), m_renderSystem.GetAntiAliasingSupport(), m_light,
                       m_gameSession.GetLevelLight(), m_balance, m_balanceFile, m_inputDevices.gamepad, *m_logHistory);
        m_performanceView.Draw(m_settings.display.performanceDisplay, pictureSize, m_renderSystem.GetStatistics());
    }
}
