#pragma once

#include "Application/LaunchOptions.h"
#include "Application/MeasuringRun.h"
#include "Audio/SoundMix.h"
#include "Audio/SoundSystem.h"
#include "Core/Logging/LogHistory.h"
#include "Core/Time/FixedTimestep.h"
#include "Core/Time/FrameLimiter.h"
#include "Editor/DrivingView.h"
#include "Editor/LevelEditor.h"
#include "Gameplay/BestResults.h"
#include "Gameplay/GameSession.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelCatalog.h"
#include "Gameplay/TankBalance.h"
#include "Input/Binding.h"
#include "Input/DeviceSelector.h"
#include "Input/InputDevices.h"
#include "Input/PressDetector.h"
#include "Input/TankControls.h"
#include "Platform/DebugInterface.h"
#include "Platform/Gamepads.h"
#include "Platform/SDLLibrary.h"
#include "Platform/Window.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"
#include "Renderer/SceneLight.h"
#include "UI/ArmorBarMotion.h"
#include "UI/DeveloperConsole.h"
#include "UI/EnemyBarsMotion.h"
#include "UI/InterfaceSounds.h"
#include "UI/LevelReport.h"
#include "UI/MissionNoteMotion.h"
#include "UI/PerformanceView.h"
#include "UI/Settings.h"
#include "UI/SettingsFile.h"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <string>

namespace SmallCaliber
{
    // Owns everything in the game and runs the main loop.
    class Application
    {
    public:
        // The history must live longer than the application. Returns a message for the player if the game cannot start.
        [[nodiscard]] static std::expected<Application, std::string> Create(const LaunchOptions& options,
                                                                            Core::LogHistory& logHistory);

        // Returns when the game is closed, or a message for the player if it cannot go on.
        [[nodiscard]] std::expected<void, std::string> Run();

    private:
        static constexpr int TicksPerSecond = 60;

        // Where the levels are and which one is played.
        struct Levels
        {
            std::filesystem::path directory;
            Gameplay::LevelCatalog catalog;
            std::string current;
            Gameplay::Level level;  // The current one, as the editor has changed it
            bool isAsInFile = true; // Otherwise it is not the level that other players know

            // For changes in the editor that are not saved yet. Empty if there is no folder for the settings either.
            std::filesystem::path autosaveDirectory;
        };

        Application(Core::LogHistory& logHistory, UI::SettingsFile settingsFile, const UI::Settings& settings,
                    Gameplay::BestResultsFile bestResultsFile, Platform::SDLLibrary SDLLibrary, Platform::Window window,
                    Platform::DebugInterface debugInterface, Renderer::RenderSystem renderSystem,
                    Audio::SoundSystem soundSystem, Audio::SoundMixFile soundMixFile, Gameplay::TankBalanceFile balanceFile,
                    Levels levels, Gameplay::GameSession gameSession, std::optional<MeasuringRun> measuringRun,
                    bool isTakingPicture);

        // For how many seconds the report at the end of the level has been shown. Empty while there is none.
        [[nodiscard]] std::optional<float> FindReportAge() const;

        // Draws the report at the end of the level, or the sheet after the last level, and does what its buttons ask for.
        // Empty while there is none.
        [[nodiscard]] std::optional<UI::LevelReportState> DrawReport();

        // Only in the campaign. A test drive of the editor stays in its level, and changes that are not saved are not lost.
        [[nodiscard]] bool CanContinue() const;

        // Such as "Level 1. Tanker Initiation". Levels that do not belong to the campaign have no number.
        [[nodiscard]] std::string GetLevelTitle() const;

        // What the first player wants in this frame, with the device that they use.
        [[nodiscard]] Input::TankControls ReadControls();

        // Brings the camera nearer or farther away while somebody plays.
        void UpdateZoom();

        // For --picture: shows the whole level instead of the tank, and after a while saves what it shows.
        void PreparePictureOfLevel(float aspectRatio);

        // One step of the simulation. All steps have the same length. The aspect ratio of the picture is width / height.
        void FixedUpdate(float aspectRatio);

        // Plays the level that was chosen in the report, in the developer console or in the editor. Its file is read anew,
        // also if it is the same level. After a mistake in the file the game goes on as before, and the log says what is
        // wrong. Has to come before anything of the frame is prepared, because the models of the last level are gone then.
        [[nodiscard]] std::expected<void, std::string> StartChosenLevel(float aspectRatio);

        // Shows the current level in the editor, at the place where the player is.
        void OpenEditor(float aspectRatio);

        // Opens and closes the editor, lets it read the keys and the mouse, and shows what it has changed.
        [[nodiscard]] std::expected<void, std::string> UpdateEditor(Platform::WindowSize pictureSize, float seconds);

        // Finds levels that have been added while the game runs.
        void UpdateLevelCatalog();

        // For --measure. Called before and after the frame is drawn.
        // After an error the game cannot go on.
        [[nodiscard]] std::expected<void, std::string> PrepareMeasuredFrame(float aspectRatio);

        // Makes the battle anew. Restart() is not enough: the random numbers go on and the physics remember the last battle,
        // so the tanks would fight differently in every mode.
        [[nodiscard]] std::expected<void, std::string> StartMeasuredBattle(float aspectRatio);
        void FinishMeasuredFrame(const FrameMeasurement& measurement, Platform::WindowSize pictureSize);

        // Once after a victory. A test drive of the editor and a level with changes that are not saved do not count.
        void KeepResult();

        // Lets the player hear what has happened in the ticks of this frame, and what goes on. The time is the one since the
        // last frame.
        void PlaySounds(float seconds);

        // Passes the settings on to the window. Returns the size of the picture that they ask for.
        [[nodiscard]] Platform::WindowSize ApplyDisplaySettings();

        // The aim of the game takes the place of the arrow of the mouse, which cannot leave the window unless the
        // player wants it so. The developer console sets it free.
        void UpdatePointer();

        // Shows and hides the developer console and the log and draws everything that lies over the game.
        void UpdateInterface(Platform::WindowSize pictureSize, float aspectRatio);

        Core::LogHistory* m_logHistory = nullptr; // Never empty; a reference could not be moved
        UI::SettingsFile m_settingsFile;
        UI::Settings m_settings;
        Gameplay::BestResultsFile m_bestResultsFile;
        bool m_isResultKept = false; // The one of the current battle

        // Destroyed from the last to the first: the renderer, then what it draws into, then SDL.
        Platform::SDLLibrary m_SDLLibrary;
        Platform::Window m_window;
        Platform::Gamepads m_gamepads;
        Platform::DebugInterface m_debugInterface;
        Renderer::RenderSystem m_renderSystem;
        Audio::SoundSystem m_soundSystem;
        Audio::SoundMixFile m_soundMixFile;
        Audio::SoundMix m_soundMix;
        UI::InterfaceSounds m_interfaceSounds;

        Gameplay::TankBalanceFile m_balanceFile;
        Gameplay::TankBalance m_balance;
        Levels m_levels;
        Gameplay::GameSession m_gameSession;
        Renderer::SceneLight m_light; // At first the one of the level; the developer console can change it
        Renderer::Scene m_scene;      // Kept between frames, so that the memory of its lists is used again

        Input::InputDevices m_inputDevices;
        Input::DeviceSelector m_deviceSelector;
        Input::TankBindings m_tankBindings;
        Input::Binding m_zoomBinding{.primary = Input::GamepadButton::RightStick}; // Besides the wheel of the mouse
        Input::PressDetector m_zoomPress;

        UI::ArmorBarMotion m_armorBarMotion;
        UI::EnemyBarsMotion m_enemyBarsMotion;
        UI::MissionNoteMotion m_missionNoteMotion;
        Input::Binding m_missionBinding{.primary = Input::Key::Tab, .alternative = Input::GamepadButton::DirectionUp};
        Input::PressDetector m_missionPress;
        bool m_isRestartWanted = false;           // At the beginning of the next frame
        std::optional<std::string> m_wantedLevel; // Likewise, with its name

        // At which age of the report the sheet after the last level has taken its place.
        std::optional<float> m_campaignEndStart;
        ImFont* m_numberFont = nullptr; // Both belong to m_debugInterface
        ImFont* m_handwriting = nullptr;
        UI::PerformanceView m_performanceView;
        UI::DeveloperConsole m_console;
        Input::Binding m_consoleBinding{.primary = Input::Key::F1};
        Input::PressDetector m_consolePress;
        Input::Binding m_logWindowBinding{.primary = Input::Key::Grave};
        Input::PressDetector m_logWindowPress;

        Editor::LevelEditor m_editor;
        Editor::DrivingView m_drivingView;

        bool m_isMeasuredCameraNear = false;        // Of the current game session
        std::optional<MeasuringRun> m_measuringRun; // Only with --measure
        bool m_isTakingPicture = false;             // Only with --picture

        Core::FrameLimiter m_frameLimiter;
        Core::FixedTimestep m_fixedTimestep{TicksPerSecond};
        std::uint64_t m_tickCount = 0;
        std::uint64_t m_frameCount = 0;
    };
}
