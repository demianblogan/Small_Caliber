#pragma once

#include "Gameplay/BestResults.h"
#include "Gameplay/LevelCatalog.h"
#include "Input/Gamepad.h"
#include "Platform/DisplayResolutions.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/SceneLight.h"
#include "UI/AudioWindow.h"
#include "UI/ControlsWindow.h"
#include "UI/DrivingViewSettings.h"
#include "UI/GameplayWindow.h"
#include "UI/LevelsMenu.h"
#include "UI/LightingWindow.h"
#include "UI/LogWindow.h"
#include "UI/Settings.h"
#include "UI/UnitsWindow.h"

#include <optional>
#include <string>
#include <string_view>

namespace SmallCaliber::UI
{
    // A bar with menus at the top of the picture and the windows that it opens, for the developer. Hidden at first. It is
    // there in Release too, because only there the speed of the game can be judged. The log has a key of its own and is shown
    // without the bar, too.
    class DeveloperConsole
    {
    public:
        void Toggle() noexcept;
        [[nodiscard]] bool IsVisible() const noexcept;

        // Changes the settings, the light and the balance when something is chosen. The light of the level is the one to go
        // back to. Called between
        // Platform::DebugInterface::StartFrame() and the drawing of the frame.
        void Draw(Settings& settings, const Platform::DisplayResolutions& resolutions,
                  const Renderer::AntiAliasingSupport& support, Renderer::SceneLight& light,
                  const Renderer::SceneLight& levelLight, Gameplay::TankBalance& balance,
                  Gameplay::TankBalanceFile& balanceFile, const Input::Gamepad& gamepad, const Gameplay::LevelCatalog& levels,
                  const Gameplay::BestResults& bestResults, std::string_view currentLevel, bool isEditorOpen,
                  Audio::SoundMix& soundMix, Audio::SoundMixFile& soundMixFile, Audio::SoundSystem& soundSystem,
                  Core::LogHistory& logHistory);

        // True once after the editor of the levels was chosen in the bar: it opens or closes.
        [[nodiscard]] bool TakeEditorSwitch() noexcept;

        // The level that was chosen in the menu Levels since the last call. It may be the one that is played already.
        [[nodiscard]] std::optional<std::string> TakeChosenLevel() noexcept;

        // True once after "Restart current level" was chosen there.
        [[nodiscard]] bool TakeRestart() noexcept;

        // True once after the best results of all levels were to be forgotten there.
        [[nodiscard]] bool TakeResultReset() noexcept;

        // What was chosen in the menu Enemy AI.
        [[nodiscard]] const DrivingViewSettings& GetDrivingView() const noexcept;

        // What the window Audio lets the developer hear: it can mute sounds and play them.
        [[nodiscard]] const AudioWindow& GetAudioWindow() const noexcept;

        // True while the mouse holds a slider: its value changes in every frame and is not worth saving yet.
        [[nodiscard]] bool IsChanging() const;

    private:
        bool m_isVisible = false;
        bool m_isEditorSwitched = false;
        LevelsMenu m_levelsMenu;
        LightingWindow m_lightingWindow;
        GameplayWindow m_gameplayWindow;
        ControlsWindow m_controlsWindow;
        UnitsWindow m_unitsWindow;
        AudioWindow m_audioWindow;
        DrivingViewSettings m_drivingView;
        LogWindow m_logWindow;
    };
}
