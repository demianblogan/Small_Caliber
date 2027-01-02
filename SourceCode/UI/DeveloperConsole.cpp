#include "UI/DeveloperConsole.h"

#include <imgui.h>

#include <array>
#include <cstddef>
#include <format>
#include <string>
#include <string_view>
#include <utility>

namespace SmallCaliber::UI
{
    namespace
    {
        // In percent.
        constexpr std::array ConsoleScales{75, 100, 125, 150, 200};

        // 0 means no limit.
        constexpr std::array FPSLimits{30, 60, 120, 240, 0};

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
            // Gray without a border: the picture is as large as the screen then.
            if (!ImGui::BeginMenu("Display Resolution", settings.screenMode == Platform::ScreenMode::Windowed))
                return;

            const Platform::WindowSize current =
                Platform::ChooseResolution(resolutions.windowed, settings.windowedResolution, resolutions.defaultWindowed);
            for (const Platform::WindowSize size : resolutions.windowed)
            {
                const std::string name = std::format("{} x {}", size.width, size.height);
                if (ImGui::MenuItem(name.c_str(), nullptr, size == current))
                    settings.windowedResolution = size;
            }

            ImGui::EndMenu();
        }

        void DrawFSRMenu(GraphicsSettings& settings, bool isAvailable)
        {
            // Gray if FSR does not work on this computer.
            if (!ImGui::BeginMenu("FSR", isAvailable))
                return;

            const bool isFSRChosen = settings.antiAliasing == Renderer::AntiAliasing::FSR;
            for (std::size_t index = 0; index < Renderer::FSRPresetNames.size(); ++index)
            {
                const auto preset = static_cast<Renderer::FSRPreset>(index);
                const std::string name =
                    std::format("{} ({}%)", Renderer::FSRPresetNames[index], Renderer::CalculateScenePercent(preset));
                if (ImGui::MenuItem(name.c_str(), nullptr, isFSRChosen && settings.FSRQuality == preset))
                {
                    settings.antiAliasing = Renderer::AntiAliasing::FSR;
                    settings.FSRQuality = preset;
                }
            }

            ImGui::EndMenu();
        }

        void DrawDLSSMenu(GraphicsSettings& settings, bool isAvailable)
        {
            // Gray on every video card but a GeForce RTX.
            if (!ImGui::BeginMenu("DLSS", isAvailable))
                return;

            const bool isDLSSChosen = settings.antiAliasing == Renderer::AntiAliasing::DLSS;
            for (std::size_t index = 0; index < Renderer::DLSSPresetNames.size(); ++index)
            {
                const auto preset = static_cast<Renderer::DLSSPreset>(index);
                const std::string name =
                    std::format("{} ({}%)", Renderer::DLSSPresetNames[index], Renderer::GetScenePercent(preset));
                if (ImGui::MenuItem(name.c_str(), nullptr, isDLSSChosen && settings.DLSSQuality == preset))
                {
                    settings.antiAliasing = Renderer::AntiAliasing::DLSS;
                    settings.DLSSQuality = preset;
                }
            }

            ImGui::EndMenu();
        }

        void DrawAntiAliasingMenu(GraphicsSettings& settings, const Renderer::AntiAliasingSupport& support)
        {
            if (!ImGui::BeginMenu("Anti-Aliasing"))
                return;

            for (const Renderer::AntiAliasing kind : {Renderer::AntiAliasing::Off, Renderer::AntiAliasing::TAA})
            {
                const std::string_view name = Renderer::AntiAliasingNames[static_cast<std::size_t>(kind)];
                if (ImGui::MenuItem(name.data(), nullptr, settings.antiAliasing == kind))
                    settings.antiAliasing = kind;
            }
            DrawFSRMenu(settings, support.isFSRAvailable);
            DrawDLSSMenu(settings, support.isDLSSAvailable);

            ImGui::EndMenu();
        }

        void DrawVSyncMenu(DisplaySettings& settings)
        {
            if (!ImGui::BeginMenu("V-Sync"))
                return;

            if (ImGui::MenuItem("On", nullptr, settings.isVSyncOn))
                settings.isVSyncOn = true;
            if (ImGui::MenuItem("Off", nullptr, !settings.isVSyncOn))
                settings.isVSyncOn = false;

            ImGui::EndMenu();
        }

        void DrawFPSLimitMenu(DisplaySettings& settings)
        {
            // Gray while the limit is not used.
            const bool isEnabled = !settings.isVSyncOn;
            if (!ImGui::BeginMenu("FPS Limit", isEnabled))
                return;

            for (const int limit : FPSLimits)
            {
                const std::string name = limit == 0 ? "Unlimited" : std::to_string(limit);
                if (ImGui::MenuItem(name.c_str(), nullptr, settings.FPSLimit == limit))
                    settings.FPSLimit = limit;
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
            DrawVSyncMenu(settings);
            DrawFPSLimitMenu(settings);
            DrawPerformanceMenu(settings);
            DrawScaleMenu(settings);

            ImGui::EndMenu();
        }

        void DrawPostEffectsMenu(Renderer::PostEffectSettings& settings, PostEffectsWindow& window)
        {
            if (!ImGui::BeginMenu("Post Effects"))
                return;

            ImGui::MenuItem("Vignette", nullptr, &settings.isVignetteOn);
            ImGui::MenuItem("Bloom", nullptr, &settings.isBloomOn);
            ImGui::MenuItem("Chromatic Aberration at Hits", nullptr, &settings.isChromaticAberrationOn);
            if (ImGui::MenuItem("Tone Curve and Sharpening", nullptr, window.IsVisible()))
                window.Toggle();

            ImGui::EndMenu();
        }

        void DrawDrivingMenu(DrivingViewSettings& settings)
        {
            if (!ImGui::BeginMenu("Driving"))
                return;

            ImGui::MenuItem("Show Map", nullptr, &settings.isMapVisible);
            ImGui::MenuItem("Show Way to Mouse", nullptr, &settings.isWayVisible);
            ImGui::MenuItem("Show Senses of Enemies", nullptr, &settings.areSensesVisible);
            ImGui::MenuItem("Send Enemies", "Right Click", &settings.isSending);
            ImGui::EndMenu();
        }

        void DrawGraphicsMenu(GraphicsSettings& settings, Renderer::PostEffectSettings& postEffects,
                              const Renderer::AntiAliasingSupport& support, LightingWindow& lightingWindow,
                              PostEffectsWindow& postEffectsWindow)
        {
            if (!ImGui::BeginMenu("Graphics"))
                return;

            DrawAntiAliasingMenu(settings, support);
            if (ImGui::MenuItem("Lighting", nullptr, lightingWindow.IsVisible()))
                lightingWindow.Toggle();
            DrawPostEffectsMenu(postEffects, postEffectsWindow);
            ImGui::MenuItem("Volumetric Grass", nullptr, &settings.isGrassVolumetric);

            ImGui::EndMenu();
        }
    }

    void DeveloperConsole::Toggle() noexcept
    {
        m_isVisible = !m_isVisible;
    }

    bool DeveloperConsole::IsVisible() const noexcept
    {
        return m_isVisible;
    }

    void DeveloperConsole::Draw(Settings& settings, const Platform::DisplayResolutions& resolutions,
                                const Renderer::AntiAliasingSupport& support, Renderer::SceneLight& light,
                                const Renderer::SceneLight& levelLight, Gameplay::TankBalance& balance,
                                Gameplay::TankBalanceFile& balanceFile, const Input::Gamepad& gamepad,
                                const Gameplay::LevelCatalog& levels, std::string_view currentLevel,
                                std::optional<bool> isEditorOpen, Audio::SoundMix& soundMix, Audio::SoundMixFile& soundMixFile,
                                Audio::SoundSystem& soundSystem, Core::LogHistory& logHistory)
    {
        if (m_isVisible)
        {
            if (ImGui::BeginMainMenuBar())
            {
                // In a menu bar a separator is a vertical line.
                DrawDisplayMenu(settings.display, resolutions);
                ImGui::Separator();
                DrawGraphicsMenu(settings.graphics, settings.postEffects, support, m_lightingWindow, m_postEffectsWindow);
                ImGui::Separator();
                if (ImGui::MenuItem("Gameplay", nullptr, m_gameplayWindow.IsVisible()))
                    m_gameplayWindow.Toggle();
                ImGui::Separator();
                if (ImGui::MenuItem("Controls", nullptr, m_controlsWindow.IsVisible()))
                    m_controlsWindow.Toggle();
                ImGui::Separator();
                if (ImGui::MenuItem("Tanks", nullptr, m_tanksWindow.IsVisible()))
                    m_tanksWindow.Toggle();
                ImGui::Separator();
                if (ImGui::MenuItem("Audio", nullptr, m_audioWindow.IsVisible()))
                    m_audioWindow.Toggle();
                ImGui::Separator();
                DrawDrivingMenu(m_drivingView);
                ImGui::Separator();
                m_levelsMenu.Draw(levels, currentLevel);
                ImGui::Separator();
                m_missionsMenu.Draw();
                ImGui::Separator();
                if (isEditorOpen.has_value())
                {
                    if (ImGui::MenuItem("Editor", nullptr, *isEditorOpen))
                        m_isEditorSwitched = true;
                    ImGui::Separator();
                }
                ImGui::MenuItem("Console", "~", &settings.logWindow.isVisible);

                ImGui::EndMainMenuBar();
            }

            m_lightingWindow.Draw(settings.lighting, light, levelLight);
            m_postEffectsWindow.Draw(settings.postEffects, settings.graphics.antiAliasing);
            m_gameplayWindow.Draw(settings.gameplay);
            m_controlsWindow.Draw(settings.controls, gamepad);
            m_tanksWindow.Draw(balance, balanceFile);
            m_audioWindow.Draw(settings.audio, soundMix, soundMixFile, soundSystem);
        }

        m_missionsMenu.Update(ImGui::GetIO().DeltaTime);
        m_logWindow.Draw(settings.logWindow, logHistory);
    }

    std::optional<std::string> DeveloperConsole::TakeChosenLevel() noexcept
    {
        return m_levelsMenu.TakeChoice();
    }

    bool DeveloperConsole::TakeRestart() noexcept
    {
        return m_levelsMenu.TakeRestart();
    }

    std::span<const Gameplay::MissionState> DeveloperConsole::GetExampleMissions() const noexcept
    {
        return m_missionsMenu.GetExample();
    }

    bool DeveloperConsole::TakeEditorSwitch() noexcept
    {
        return std::exchange(m_isEditorSwitched, false);
    }

    const DrivingViewSettings& DeveloperConsole::GetDrivingView() const noexcept
    {
        return m_drivingView;
    }

    const AudioWindow& DeveloperConsole::GetAudioWindow() const noexcept
    {
        return m_audioWindow;
    }

    bool DeveloperConsole::IsChanging() const
    {
        return ImGui::IsAnyItemActive();
    }
}
