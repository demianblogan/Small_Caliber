#include "Application/Application.h"

#include "Core/Files/Path.h"
#include "Core/Files/ProjectDirectory.h"
#include "Core/Logging/Log.h"
#include "Core/Profiling/Profiler.h"
#include "Core/Time/FrameTimer.h"
#include "Editor/LevelDocument.h"
#include "Gameplay/BattleScene.h"
#include "Gameplay/HeavyScene.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/LevelFile.h"
#include "Platform/ExecutableDirectory.h"
#include "Platform/ProcessorName.h"
#include "Platform/Sleep.h"
#include "Platform/UserDirectory.h"
#include "UI/ArmorBar.h"
#include "UI/DamageNumbers.h"
#include "UI/EnemyBars.h"
#include "UI/LevelReport.h"
#include "UI/MissionNote.h"
#include "World/LevelCamera.h"

#include <glm/vec2.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace SmallCaliber
{
    using namespace Core;

    namespace
    {
        std::filesystem::path FindSettingsFile(const LaunchOptions& options)
        {
            // The settings of the player are neither used nor changed then.
            if (options.isMeasuring || options.isTakingPicture)
                return {};

            if (!options.settingsPath.empty())
                return options.settingsPath;

            const std::filesystem::path directory = Platform::GetUserDirectory();

            return directory.empty() ? directory : directory / "Settings.json";
        }

        // In the project if the game runs from there, like the levels.
        Audio::SoundSystem CreateSoundSystem(const LaunchOptions& options)
        {
            const std::filesystem::path gameDirectory = Platform::GetExecutableDirectory();
            const std::filesystem::path projectDirectory = FindProjectDirectory(gameDirectory);

            return Audio::SoundSystem::Create(
                (projectDirectory.empty() ? gameDirectory : projectDirectory) / "Assets" / "Sounds",
                options.isTakingPicture ? Audio::SoundOutput::None : Audio::SoundOutput::Speakers);
        }

        Audio::SoundMixFile FindSoundMixFile()
        {
            const std::filesystem::path relativePath = std::filesystem::path("Assets") / "Balance" / "Sounds.json";
            const std::filesystem::path gameDirectory = Platform::GetExecutableDirectory();
            const std::filesystem::path projectDirectory = FindProjectDirectory(gameDirectory);

            return Audio::SoundMixFile(gameDirectory / relativePath,
                                       projectDirectory.empty() ? std::filesystem::path() : projectDirectory / relativePath);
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

        // In the project if the game runs from there: a changed level can be played without a build.
        std::filesystem::path FindLevelDirectory()
        {
            const std::filesystem::path gameDirectory = Platform::GetExecutableDirectory();
            const std::filesystem::path projectDirectory = FindProjectDirectory(gameDirectory);

            return (projectDirectory.empty() ? gameDirectory : projectDirectory) / "Assets" / "Levels";
        }

        std::string ChooseFirstLevel(const LaunchOptions& options, const Gameplay::LevelCatalog& catalog,
                                     const Gameplay::BestResults& bestResults)
        {
            if (!options.levelName.empty())
                return options.levelName;

            // Always the same one, so that the measurements of all versions can be compared. A battle needs real enemies and
            // the landscape of a real level.
            if (!options.isBattle && (options.isMeasuring || options.isSceneHeavy))
                return std::string(Gameplay::TestLevelName);

            return Gameplay::FindLevelToPlay(catalog.campaign, bestResults);
        }

        std::filesystem::path GetMeasurementFolder(const LaunchOptions& options, const std::string& levelName)
        {
            std::u8string name = u8"Measurement";
            if (options.isSceneHeavy)
                name += u8"OfHeavyScene";
            else if (levelName != Gameplay::TestLevelName)
                name += u8"Of" + std::u8string(levelName.begin(), levelName.end()); // UTF-8 and not the code page of Windows

            if (options.isBattle)
                name += u8"InBattle";
            if (options.isShooting)
                name += u8"WithShots";
            if (options.isCameraNear)
                name += u8"Near";

            return name;
        }

        // So long the picture of a level becomes smooth and the plants begin to sway.
        constexpr std::uint64_t FramesBeforePicture = 30;

        // Width / height. A minimized window has no size, but its picture still needs a shape.
        float CalculateAspectRatio(Platform::WindowSize size)
        {
            return static_cast<float>(std::max(size.width, 1)) / static_cast<float>(std::max(size.height, 1));
        }
    }

    std::expected<Application, std::string> Application::Create(const LaunchOptions& options, LogHistory& logHistory)
    {
        const std::filesystem::path settingsPath = FindSettingsFile(options);
        UI::SettingsFile settingsFile(settingsPath);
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

        const std::filesystem::path levelDirectory = FindLevelDirectory();
        std::expected<Gameplay::LevelCatalog, std::string> levelCatalog = Gameplay::LoadLevelCatalog(levelDirectory);
        if (!levelCatalog.has_value())
            return std::unexpected(levelCatalog.error());

        // Beside the settings, and like them neither read nor written while measuring.
        Gameplay::BestResultsFile bestResultsFile(settingsPath.empty() ? settingsPath
                                                                       : settingsPath.parent_path() / "BestResults.json");
        std::string levelName = ChooseFirstLevel(options, *levelCatalog, bestResultsFile.GetResults());
        std::expected<Gameplay::Level, std::string> level =
            Gameplay::LoadLevel(Gameplay::GetLevelPath(levelDirectory, levelName));
        if (!level.has_value())
            return std::unexpected(level.error());

        if (options.isSceneHeavy)
            level = Gameplay::CreateHeavyScene(std::move(*level));
        if (options.isBattle)
            level = Gameplay::CreateBattle(std::move(*level));

        std::expected<Gameplay::GameSession, std::string> gameSession = Gameplay::GameSession::Create(
            *renderSystem, *level, CalculateAspectRatio(window->GetSizeInPixels()), options.isSceneHeavy);
        if (!gameSession.has_value())
            return std::unexpected(gameSession.error());

        std::optional<MeasuringRun> measuringRun;
        if (options.isMeasuring)
        {
            std::expected<std::vector<MeasuringStep>, std::string> steps =
                ChooseMeasuringSteps(CreateMeasuringSteps(), options.measuredMode);
            if (!steps.has_value())
                return std::unexpected(steps.error());

            const bool isTestLevel = levelName == Gameplay::TestLevelName;
            std::optional<glm::vec2> wayToMiddle;
            if (options.isBattle)
                wayToMiddle = glm::vec2(0.0f); // The battle is where the player starts
            else if (!isTestLevel)
                wayToMiddle = FindWayToMiddle(level->playerPlace);

            measuringRun.emplace(Platform::GetExecutableDirectory() / GetMeasurementFolder(options, levelName),
                                 MeasuredComputer{.videoCard = renderSystem->GetVideoCardDescription(),
                                                  .processor = Platform::GetProcessorName()},
                                 MeasuredLevel{.name = std::format("{}{}{}", levelName, options.isBattle ? ", a battle" : "",
                                                                   options.isCameraNear ? ", camera near" : ""),
                                               .wayToMiddle = wayToMiddle,
                                               .isShooting = options.isShooting || options.isBattle,
                                               .isBattle = options.isBattle,
                                               .isCameraNear = options.isCameraNear},
                                 std::move(*steps));
        }

        Application application(
            logHistory, std::move(settingsFile), settings, std::move(bestResultsFile), std::move(*SDLLibrary),
            std::move(*window), std::move(*debugInterface), std::move(*renderSystem), CreateSoundSystem(options),
            FindSoundMixFile(), FindBalanceFile(),
            Levels{.directory = levelDirectory,
                   .catalog = std::move(*levelCatalog),
                   .current = std::move(levelName),
                   .level = std::move(*level),
                   .isAsInFile = !options.isSceneHeavy && !options.isBattle,
                   .autosaveDirectory = settingsPath.empty() ? settingsPath : settingsPath.parent_path() / "Autosaves"},
            std::move(*gameSession), std::move(measuringRun), options.isTakingPicture);
        if (options.isEditorOpen)
            application.OpenEditor(CalculateAspectRatio(application.m_window.GetSizeInPixels()));

        return application;
    }

    Application::Application(LogHistory& logHistory, UI::SettingsFile settingsFile, const UI::Settings& settings,
                             Gameplay::BestResultsFile bestResultsFile, Platform::SDLLibrary SDLLibrary,
                             Platform::Window window, Platform::DebugInterface debugInterface,
                             Renderer::RenderSystem renderSystem, Audio::SoundSystem soundSystem,
                             Audio::SoundMixFile soundMixFile, Gameplay::TankBalanceFile balanceFile, Levels levels,
                             Gameplay::GameSession gameSession, std::optional<MeasuringRun> measuringRun, bool isTakingPicture)
        : m_logHistory(&logHistory)
        , m_settingsFile(std::move(settingsFile))
        , m_settings(settings)
        , m_bestResultsFile(std::move(bestResultsFile))
        , m_SDLLibrary(std::move(SDLLibrary))
        , m_window(std::move(window))
        , m_debugInterface(std::move(debugInterface))
        , m_renderSystem(std::move(renderSystem))
        , m_soundSystem(std::move(soundSystem))
        , m_soundMixFile(std::move(soundMixFile))
        , m_soundMix(m_soundMixFile.Load())
        , m_balanceFile(std::move(balanceFile))
        , m_balance(m_balanceFile.Load())
        , m_levels(std::move(levels))
        , m_gameSession(std::move(gameSession))
        , m_light(m_gameSession.GetLevelLight())
        , m_numberFont(m_debugInterface.LoadFont("TekturBold.ttf"))
        , m_handwriting(m_debugInterface.LoadFont("PangolinRegular.ttf"))
        , m_measuringRun(std::move(measuringRun))
        , m_isTakingPicture(isTakingPicture)
    {}

    std::expected<void, std::string> Application::Run()
    {
        Log::Write(LogCategory::Core, LogLevel::Info, "The main loop has started");

        FrameTimer frameTimer(Clock::now());
        while (!m_window.IsCloseRequested() && !(m_measuringRun.has_value() && m_measuringRun->IsFinished()) &&
               !(m_isTakingPicture && m_frameCount > FramesBeforePicture))
        {
            m_renderSystem.WaitForNextFrame();
            Platform::SleepPrecisely(m_frameLimiter.PlanFrame(Clock::now(), UI::GetUsedFPSLimit(m_settings.display)));
            const Duration frameTime = frameTimer.StartFrame(Clock::now());

            m_window.ProcessEvents(m_inputDevices, m_gamepads);
            // After the events: while the window is minimized or dragged, their processing waits for a long time.
            const TimePoint workStart = Clock::now();
            const Platform::WindowSize pictureSize = ApplyDisplaySettings();
            m_debugInterface.StartFrame(m_window, pictureSize, static_cast<float>(m_settings.display.consoleScale) / 100.0f);

            const float aspectRatio = CalculateAspectRatio(pictureSize);
            if (const auto started = StartChosenLevel(aspectRatio); !started.has_value())
                return started;
            if (const auto updated = UpdateEditor(pictureSize, std::chrono::duration<float>(frameTime).count());
                !updated.has_value())
                return updated;

            UpdateZoom();
            m_gameSession.SetBalance(m_balance); // The developer console may have changed it
            if (m_measuringRun.has_value())
            {
                if (const auto prepared = PrepareMeasuredFrame(aspectRatio); !prepared.has_value())
                    return prepared;
            }
            else if (!m_isTakingPicture && !m_editor.IsEditing())
                m_gameSession.SetControls(FindReportAge().has_value() ? Input::TankControls{} : ReadControls());
            const int tickCount =
                m_fixedTimestep.Advance(m_measuringRun.has_value() ? m_fixedTimestep.GetTickDuration() : frameTime);
            for (int tick = 0; tick < tickCount; ++tick)
                FixedUpdate(aspectRatio);
            KeepResult();
            PlaySounds(std::chrono::duration<float>(frameTime).count());

            m_gameSession.SetAimSize(static_cast<float>(m_settings.gameplay.aimSize) / 100.0f);
            m_gameSession.SetAimAssist(m_settings.gameplay.isAimAssistOn);
            m_gameSession.SetCameraShake(m_settings.gameplay.isCameraShakeOn);
            // While measuring, the picture stays the same as in the measurements of older versions.
            m_gameSession.SetCameraFollowingAim(!m_measuringRun.has_value() && m_settings.gameplay.isCameraFollowingAim);
            m_gameSession.SetTapeVisibility(m_settings.gameplay.isTapeAlwaysVisible || m_isTakingPicture ||
                                                    m_editor.IsEditing()
                                                ? Gameplay::TapeVisibility::Always
                                                : Gameplay::TapeVisibility::NearPlayers);
            m_gameSession.UpdateScene(m_scene, aspectRatio, m_fixedTimestep.GetInterpolationFactor());

            m_scene.light = m_light;
            m_scene.lighting = m_settings.lighting;
            m_scene.antiAliasing = m_settings.graphics.antiAliasing;
            m_scene.FSRQuality = m_settings.graphics.FSRQuality;
            m_scene.DLSSQuality = m_settings.graphics.DLSSQuality;
            m_scene.isGrassVolumetric = m_settings.graphics.isGrassVolumetric;
            m_scene.postEffects = m_settings.postEffects;
            if (m_editor.IsEditing())
                m_editor.ChangeScene(m_gameSession, m_scene, aspectRatio);

            if (m_measuringRun.has_value())
            {
                if (std::optional<std::filesystem::path> path = m_measuringRun->TakePicturePath(); path.has_value())
                    m_renderSystem.SavePictureOfNextFrame(std::move(*path));
            }
            else if (m_isTakingPicture)
                PreparePictureOfLevel(aspectRatio);
            else
            {
                if (FindReportAge().has_value())
                    m_scene.marks.clear(); // Nobody aims any more
                UpdateInterface(pictureSize, aspectRatio);
            }
            UpdatePointer();
            if (!m_console.IsChanging())
                m_settingsFile.SaveIfChanged(m_settings);

            m_debugInterface.FinishFrame();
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

    std::optional<float> Application::FindReportAge() const
    {
        if (m_measuringRun.has_value() || m_isTakingPicture || m_editor.IsEditing())
            return std::nullopt;

        return UI::FindLevelReportAge(m_gameSession.GetResult(),
                                      m_gameSession.GetTime(m_fixedTimestep.GetInterpolationFactor()));
    }

    std::string Application::GetLevelTitle() const
    {
        const std::vector<std::string>& campaign = m_levels.catalog.campaign;
        const auto level = std::ranges::find(campaign, m_levels.current);

        return level != campaign.end() ? std::format("Level {}. {}", level - campaign.begin() + 1, m_levels.level.title)
                                       : m_levels.level.title;
    }

    std::optional<UI::LevelReportState> Application::DrawReport()
    {
        const std::optional<float> age = FindReportAge();
        if (!age.has_value())
        {
            m_campaignEndStart.reset(); // A level has begun
            return std::nullopt;
        }

        const UI::LevelReportState state =
            m_campaignEndStart.has_value()
                ? UI::DrawCampaignEnd(*age - *m_campaignEndStart, m_handwriting, m_numberFont)
                : UI::DrawLevelReport(*m_gameSession.GetResult(), m_gameSession.GetMissions(), GetLevelTitle(), CanContinue(),
                                      *age, m_handwriting, m_numberFont);
        if (state.clickedButton == UI::ReportButton::Restart)
            m_isRestartWanted = true;
        else if (state.clickedButton == UI::ReportButton::FirstLevel)
            m_wantedLevel = m_levels.catalog.campaign.front();
        else if (state.clickedButton == UI::ReportButton::Continue)
        {
            m_wantedLevel = Gameplay::FindNextLevel(m_levels.catalog, m_levels.current);
            if (!m_wantedLevel.has_value())
                m_campaignEndStart = *age;
        }

        return state;
    }

    bool Application::CanContinue() const
    {
        return !m_editor.IsOpen() && m_levels.isAsInFile && std::ranges::contains(m_levels.catalog.campaign, m_levels.current);
    }

    void Application::UpdateZoom()
    {
        // Read in any case, or what is done in the editor would move the camera of the game later.
        const float notches = m_inputDevices.mouse.TakeWheelTurn();
        const bool isPressed = m_zoomPress.Update(m_inputDevices.IsHeld(m_zoomBinding));

        // Pictures and measurements can be compared only if all of them show the same.
        if (m_measuringRun.has_value() || m_isTakingPicture || m_editor.IsEditing())
            return;

        if (notches != 0.0f)
            m_gameSession.ZoomCamera(notches);
        if (isPressed)
            m_gameSession.ToggleCameraZoom();
    }

    std::expected<void, std::string> Application::StartChosenLevel(float aspectRatio)
    {
        std::optional<std::string> name = std::exchange(m_wantedLevel, std::nullopt);
        if (std::optional<std::string> chosen = m_console.TakeChosenLevel(); chosen.has_value())
            name = std::move(chosen);
        if (m_editor.IsOpen())
        {
            if (name.has_value())
                m_editor.RequestLevel(std::move(*name));
            name = m_editor.TakeChosenLevel();
        }
        if (!name.has_value())
            return {};

        const TimePoint start = Clock::now();
        std::expected<Gameplay::Level, std::string> level =
            Gameplay::LoadLevel(Gameplay::GetLevelPath(m_levels.directory, *name));
        if (!level.has_value())
        {
            // The whole path would push the mistake itself out of the window.
            Log::Write(LogCategory::Gameplay, LogLevel::Error, "{}",
                       ReplaceFolder(level.error(), ConvertToUTF8(m_levels.directory), "Levels"));
            m_settings.logWindow.isVisible = true;
            return {};
        }

        if (const auto removed = m_renderSystem.RemoveModels(); !removed.has_value())
            return removed;

        std::expected<Gameplay::GameSession, std::string> gameSession =
            Gameplay::GameSession::Create(m_renderSystem, *level, aspectRatio, false);
        if (!gameSession.has_value())
            return std::unexpected(gameSession.error());

        m_gameSession = std::move(*gameSession);
        m_isResultKept = false;
        m_light = m_gameSession.GetLevelLight();
        const bool isSameLevel = m_levels.current == *name;
        m_levels.current = std::move(*name);
        m_levels.level = std::move(*level);
        m_levels.isAsInFile = true;
        if (m_editor.IsOpen() && isSameLevel)
            m_editor.SetLevel(m_levels.level);
        else if (m_editor.IsOpen())
            OpenEditor(aspectRatio);
        Log::Write(LogCategory::Gameplay, LogLevel::Info, "The level {} was loaded in {} ms", m_levels.current,
                   std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());

        return {};
    }

    void Application::OpenEditor(float aspectRatio)
    {
        m_editor.Open(Editor::LevelLocation{.directory = m_levels.directory,
                                            .autosaveDirectory = m_levels.autosaveDirectory,
                                            .name = m_levels.current},
                      m_levels.level, m_gameSession.GetCamera(aspectRatio).target);
    }

    std::expected<void, std::string> Application::UpdateEditor(Platform::WindowSize pictureSize, float seconds)
    {
        const float aspectRatio = CalculateAspectRatio(pictureSize);
        if (m_console.TakeEditorSwitch())
        {
            if (m_editor.IsOpen())
                m_editor.Close();
            else
                OpenEditor(aspectRatio);
            m_console.Toggle(); // Its bar has done its work and would only take room
        }

        m_editor.Update(m_inputDevices, aspectRatio, seconds, m_gameSession);
        if (std::optional<Gameplay::Level> level = m_editor.TakeChangedLevel(); level.has_value())
        {
            const TimePoint start = Clock::now();
            const bool isLightNew = level->light != m_levels.level.light;
            m_levels.level = std::move(*level);
            if (const auto rebuilt = m_gameSession.Rebuild(m_renderSystem, m_levels.level, aspectRatio); !rebuilt.has_value())
                return rebuilt;
            if (isLightNew)
                m_light = m_gameSession.GetLevelLight();

            Log::Write(LogCategory::Gameplay, LogLevel::Debug, "The level was built again in {} ms",
                       std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count());
        }
        const bool isRestartWanted = std::exchange(m_isRestartWanted, false);
        if (m_console.TakeResultReset())
            m_bestResultsFile.Reset();
        if (m_editor.TakeRestart() || m_console.TakeRestart() || isRestartWanted)
        {
            m_gameSession.Restart(aspectRatio);
            m_isResultKept = false;
        }
        if (m_editor.IsOpen())
        {
            m_levels.current = m_editor.GetLevelName();
            m_levels.isAsInFile = !m_editor.IsLevelChanged();
        }
        if (m_editor.TakeCatalogChange())
            UpdateLevelCatalog();

        return m_editor.PrepareTool(m_renderSystem, m_gameSession, pictureSize);
    }

    void Application::UpdateLevelCatalog()
    {
        std::expected<Gameplay::LevelCatalog, std::string> catalog = Gameplay::LoadLevelCatalog(m_levels.directory);
        if (catalog.has_value())
            m_levels.catalog = std::move(*catalog);
        else
            Log::Write(LogCategory::Gameplay, LogLevel::Error, "{}", catalog.error());
    }

    void Application::PreparePictureOfLevel(float aspectRatio)
    {
        m_scene.camera = World::CreateOverviewCamera(m_gameSession.GetLevelSize(), aspectRatio);
        m_scene.marks.clear();
        if (m_frameCount != FramesBeforePicture)
            return;

        const std::u8string name(m_levels.current.begin(), m_levels.current.end()); // UTF-8 and not the code page of Windows
        const std::filesystem::path path = Platform::GetExecutableDirectory() / "LevelPictures" / (name + u8".png");
        std::error_code error; // If it fails, saving the picture fails, too, and says why
        std::filesystem::create_directories(path.parent_path(), error);
        m_renderSystem.SavePictureOfNextFrame(path);
        Log::Write(LogCategory::Core, LogLevel::Info, "The picture of the level: {}", ConvertToUTF8(path));
    }

    std::expected<void, std::string> Application::PrepareMeasuredFrame(float aspectRatio)
    {
        const MeasuringStep& step = m_measuringRun->GetStep();
        m_settings.display.isVSyncOn = false;
        // Nobody wants to hear the same battle again and again. It costs as much time as loud sounds.
        m_settings.audio.master = 0;
        m_settings.graphics.antiAliasing = step.antiAliasing;
        m_settings.graphics.FSRQuality = step.FSRQuality;
        m_settings.graphics.DLSSQuality = step.DLSSQuality;
        m_scene.DLSSNetwork = step.DLSSNetwork;

        if (m_measuringRun->TakeStepStart())
        {
            Log::Write(LogCategory::Core, LogLevel::Info, "Measuring: {}", step.name);
            const MeasuredLevel& measured = m_measuringRun->GetLevel();
            if (!measured.isBattle)
                m_gameSession.Restart(aspectRatio);
            else if (const auto started = StartMeasuredBattle(aspectRatio); !started.has_value())
                return started;
            if (measured.isCameraNear != m_isMeasuredCameraNear)
            {
                m_gameSession.ToggleCameraZoom();
                m_isMeasuredCameraNear = measured.isCameraNear;
            }
        }
        m_gameSession.SetPlayerInvulnerable(true); // Every mode has to be measured in the same way

        return {};
    }

    std::expected<void, std::string> Application::StartMeasuredBattle(float aspectRatio)
    {
        if (const auto removed = m_renderSystem.RemoveModels(); !removed.has_value())
            return removed;

        std::expected<Gameplay::GameSession, std::string> battle =
            Gameplay::GameSession::Create(m_renderSystem, m_levels.level, aspectRatio, false);
        if (!battle.has_value())
            return std::unexpected(battle.error());

        m_gameSession = std::move(*battle);
        m_gameSession.SetBalance(m_balance);
        m_isMeasuredCameraNear = false;

        return {};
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
            if (m_measuringRun->IsEnemyExploding())
                m_gameSession.DestroyNearestEnemy();
            m_measuringRun->FinishTick();
        }

        const float seconds = std::chrono::duration<float>(m_fixedTimestep.GetTickDuration()).count();
        if (m_editor.IsEditing())
            m_gameSession.Rest(seconds);
        else
            m_gameSession.FixedUpdate(aspectRatio, seconds);
        ++m_tickCount;
    }

    void Application::KeepResult()
    {
        const std::optional<Gameplay::LevelResult>& result = m_gameSession.GetResult();
        if (!result.has_value() || std::exchange(m_isResultKept, true) || m_editor.IsOpen() || !m_levels.isAsInFile)
            return;

        m_bestResultsFile.Add(m_levels.current, *result, Gameplay::FindStars(*result, m_gameSession.GetMissions()));
    }

    void Application::PlaySounds(float seconds)
    {
        PROFILE_ZONE("Play sounds");

        const UI::AudioSettings& settings = m_settings.audio;
        const auto convert = [](int percent) { return static_cast<float>(percent) / 100.0f; };
        // The categories are in the order of Audio::SoundCategory.
        m_soundSystem.SetVolumes(Audio::Volumes{
            .master = convert(settings.master),
            .categories = {convert(settings.effects), convert(settings.ambient), convert(settings.UI),
                           convert(settings.music)},
        });

        // In the editor everything stands still.
        const UI::AudioWindow& window = m_console.GetAudioWindow();
        std::vector<Audio::SoundLoop> loops;
        if (!m_editor.IsEditing())
        {
            loops = m_gameSession.FindSoundLoops();
            if (!FindReportAge().has_value())
                loops.push_back({.sound = Audio::Sound::Level1Music}); // In every level, until the others have their own
            else
                loops.push_back({.sound = m_gameSession.GetResult()->isWon ? Audio::Sound::Victory : Audio::Sound::Defeat});
        }
        if (const std::optional<Audio::SoundLoop> preview = window.GetPreviewLoop(); preview.has_value())
            loops.push_back(*preview);

        m_soundSystem.SetMix(window.CreateHeardMix(m_soundMix));
        m_soundSystem.SetLoops(loops);
        m_soundSystem.Update(m_gameSession.GetPlayerPlace(), seconds);
        for (const Audio::SoundEvent& event : m_gameSession.TakeSounds())
            m_soundSystem.Play(event);
        for (const Audio::SoundEvent& event : m_interfaceSounds.Take())
            m_soundSystem.Play(event);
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
        const bool isAiming = !m_editor.IsEditing() && !FindReportAge().has_value();
        m_window.KeepPointerInside(isAiming && !m_console.IsVisible());
        if (isAiming && m_window.HasFocus())
            m_debugInterface.HidePointer();
    }

    void Application::UpdateInterface(Platform::WindowSize pictureSize, float aspectRatio)
    {
        PROFILE_ZONE("Update interface");

        if (m_consolePress.Update(m_inputDevices.IsHeld(m_consoleBinding)))
        {
            m_console.Toggle();
            if (m_console.IsVisible())
                UpdateLevelCatalog();
        }
        if (m_logWindowPress.Update(m_inputDevices.IsHeld(m_logWindowBinding)))
            m_settings.logWindow.isVisible = !m_settings.logWindow.isVisible;

        m_console.Draw(m_settings, m_window.GetDisplayResolutions(), m_renderSystem.GetAntiAliasingSupport(), m_light,
                       m_gameSession.GetLevelLight(), m_balance, m_balanceFile, m_inputDevices.gamepad, m_levels.catalog,
                       m_bestResultsFile.GetResults(), m_levels.current, m_editor.IsOpen(), m_soundMix, m_soundMixFile,
                       m_soundSystem, *m_logHistory);
        const double levelTime = m_gameSession.GetTime(m_fixedTimestep.GetInterpolationFactor());
        m_enemyBarsMotion.Update(m_gameSession.FindHurtEnemies(m_scene.camera, m_fixedTimestep.GetInterpolationFactor()),
                                 levelTime);
        m_armorBarMotion.Update(m_gameSession.GetPlayerHealth(), levelTime);
        m_missionNoteMotion.Update(m_gameSession.GetMissions(), levelTime);
        if (m_missionPress.Update(m_inputDevices.IsHeld(m_missionBinding)) && !m_editor.IsEditing())
            m_missionNoteMotion.Toggle();
        if (!m_editor.IsEditing())
        {
            m_interfaceSounds.WatchNote(m_missionNoteMotion);
            if (m_settings.gameplay.areEnemyBarsShown)
                UI::DrawEnemyBars(m_enemyBarsMotion, levelTime, m_scene.camera, aspectRatio);
            if (m_settings.gameplay.areDamageNumbersShown)
                UI::DrawDamageNumbers(m_gameSession.GetHitSigns(), levelTime, m_scene.camera, aspectRatio, m_numberFont);
            UI::DrawArmorBar(m_armorBarMotion, m_numberFont);
            UI::DrawMissionNote(m_missionNoteMotion, m_handwriting, m_numberFont);
            m_drivingView.Draw(m_console.GetDrivingView(), m_gameSession, m_scene.camera, aspectRatio,
                               m_fixedTimestep.GetInterpolationFactor());
        }
        const std::optional<UI::LevelReportState> report = DrawReport();
        m_interfaceSounds.WatchReport(report);
        if (report.has_value() && report->clickedButton == UI::ReportButton::Continue)
            m_interfaceSounds.WatchReport(std::nullopt); // The next sheet is another one
        m_editor.Draw(m_levels.catalog, aspectRatio, m_gameSession,
                      m_settings.editor); // Its bar is below the one of the console
        m_performanceView.Draw(m_settings.display.performanceDisplay, pictureSize, m_renderSystem.GetStatistics());
    }
}
