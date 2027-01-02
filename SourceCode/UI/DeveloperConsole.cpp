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
            if (!ImGui::BeginMenu("Screen mode"))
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
            if (!ImGui::BeginMenu("Display resolution", settings.screenMode == Platform::ScreenMode::Windowed))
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

        // Gray without anti-aliasing, because nothing has made the picture softer then. DLSS has a strength of its own.
        void DrawSharpness(Renderer::PostEffectSettings& settings, Renderer::AntiAliasing antiAliasing)
        {
            const bool isDLSSChosen = antiAliasing == Renderer::AntiAliasing::DLSS;
            const Renderer::PostEffectSettings defaults;
            const int defaultSharpness = isDLSSChosen ? defaults.sharpnessWithDLSS : defaults.sharpness;
            int& sharpness = isDLSSChosen ? settings.sharpnessWithDLSS : settings.sharpness;

            ImGui::BeginDisabled(antiAliasing == Renderer::AntiAliasing::Off);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
            ImGui::SliderInt("Sharpness", &sharpness, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
            ImGui::SameLine();
            ImGui::BeginDisabled(sharpness == defaultSharpness);
            if (ImGui::Button("Reset"))
                sharpness = defaultSharpness;
            ImGui::EndDisabled();
            ImGui::EndDisabled();
        }

        void DrawAntiAliasingMenu(GraphicsSettings& settings, Renderer::PostEffectSettings& postEffects,
                                  const Renderer::AntiAliasingSupport& support)
        {
            if (!ImGui::BeginMenu("Anti-aliasing"))
                return;

            for (const Renderer::AntiAliasing kind : {Renderer::AntiAliasing::Off, Renderer::AntiAliasing::TAA})
            {
                const std::string_view name = Renderer::AntiAliasingNames[static_cast<std::size_t>(kind)];
                if (ImGui::MenuItem(name.data(), nullptr, settings.antiAliasing == kind))
                    settings.antiAliasing = kind;
            }
            DrawFSRMenu(settings, support.isFSRAvailable);
            DrawDLSSMenu(settings, support.isDLSSAvailable);
            ImGui::Separator();
            DrawSharpness(postEffects, settings.antiAliasing);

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
            if (!ImGui::BeginMenu("FPS limit", isEnabled))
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
            if (!ImGui::BeginMenu("Show performance"))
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
            if (!ImGui::BeginMenu("UI scale"))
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

        void DrawPostEffectsMenu(Renderer::PostEffectSettings& settings)
        {
            if (!ImGui::BeginMenu("Post effects"))
                return;

            ImGui::MenuItem("Vignette", nullptr, &settings.isVignetteOn);
            ImGui::MenuItem("Bloom", nullptr, &settings.isBloomOn);
            ImGui::MenuItem("Chromatic aberration", nullptr, &settings.isChromaticAberrationOn);

            ImGui::EndMenu();
        }

        void DrawEnemyAIMenu(DrivingViewSettings& settings)
        {
            if (!ImGui::BeginMenu("Enemy AI"))
                return;

            ImGui::MenuItem("Show passability map", nullptr, &settings.isMapVisible);
            ImGui::MenuItem("Draw route to mouse pointer", nullptr, &settings.isWayVisible);
            ImGui::MenuItem("Show enemy senses", nullptr, &settings.areSensesVisible);
            ImGui::MenuItem("Send enemies", "Right click", &settings.isSending);
            ImGui::EndMenu();
        }

        void DrawGraphicsMenu(GraphicsSettings& settings, Renderer::PostEffectSettings& postEffects,
                              const Renderer::AntiAliasingSupport& support, LightingWindow& lightingWindow)
        {
            if (!ImGui::BeginMenu("Graphics"))
                return;

            DrawAntiAliasingMenu(settings, postEffects, support);
            if (ImGui::MenuItem("Lighting", nullptr, lightingWindow.IsVisible()))
                lightingWindow.Toggle();
            DrawPostEffectsMenu(postEffects);
            ImGui::MenuItem("Volumetric grass and crops", nullptr, &settings.isGrassVolumetric);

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
                                const Gameplay::LevelCatalog& levels, const Gameplay::BestResults& bestResults,
                                std::string_view currentLevel, bool isEditorOpen, Audio::SoundMix& soundMix,
                                Audio::SoundMixFile& soundMixFile, Audio::SoundSystem& soundSystem,
                                Core::LogHistory& logHistory)
    {
        if (m_isVisible)
        {
            if (ImGui::BeginMainMenuBar())
            {
                // In a menu bar a separator is a vertical line.
                DrawDisplayMenu(settings.display, resolutions);
                ImGui::Separator();
                DrawGraphicsMenu(settings.graphics, settings.postEffects, support, m_lightingWindow);
                ImGui::Separator();
                if (ImGui::MenuItem("Gameplay", nullptr, m_gameplayWindow.IsVisible()))
                    m_gameplayWindow.Toggle();
                ImGui::Separator();
                if (ImGui::MenuItem("Controls", nullptr, m_controlsWindow.IsVisible()))
                    m_controlsWindow.Toggle();
                ImGui::Separator();
                if (ImGui::MenuItem("Units", nullptr, m_unitsWindow.IsVisible()))
                    m_unitsWindow.Toggle();
                ImGui::Separator();
                if (ImGui::MenuItem("Audio", nullptr, m_audioWindow.IsVisible()))
                    m_audioWindow.Toggle();
                ImGui::Separator();
                DrawEnemyAIMenu(m_drivingView);
                ImGui::Separator();
                m_levelsMenu.Draw(levels, bestResults, currentLevel);
                ImGui::Separator();
                if (ImGui::MenuItem("Editor", nullptr, isEditorOpen))
                    m_isEditorSwitched = true;
                ImGui::Separator();
                ImGui::MenuItem("Console", "~", &settings.logWindow.isVisible);

                ImGui::EndMainMenuBar();
            }

            m_lightingWindow.Draw(settings.lighting, light, levelLight);
            m_gameplayWindow.Draw(settings.gameplay);
            m_controlsWindow.Draw(settings.controls, gamepad);
            m_unitsWindow.Draw(balance, balanceFile);
            m_audioWindow.Draw(settings.audio, soundMix, soundMixFile, soundSystem);
        }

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

    bool DeveloperConsole::TakeResultReset() noexcept
    {
        return m_levelsMenu.TakeResultReset();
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
