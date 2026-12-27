#pragma once

#include "Input/Gamepad.h"
#include "Platform/DisplayResolutions.h"
#include "Renderer/AntiAliasing.h"
#include "Renderer/SceneLight.h"
#include "UI/ControlsWindow.h"
#include "UI/GameplayWindow.h"
#include "UI/LightingWindow.h"
#include "UI/LogWindow.h"
#include "UI/PlayerWindow.h"
#include "UI/PostEffectsWindow.h"
#include "UI/Settings.h"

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
        // back to. Called between Platform::DebugInterface::StartFrame()
        // and the drawing of the frame.
        void Draw(Settings& settings, const Platform::DisplayResolutions& resolutions,
                  const Renderer::AntiAliasingSupport& support, Renderer::SceneLight& light,
                  const Renderer::SceneLight& levelLight, Gameplay::TankBalance& balance,
                  Gameplay::TankBalanceFile& balanceFile, const Input::Gamepad& gamepad, Core::LogHistory& logHistory);

        // True while the mouse holds a slider: its value changes in every frame and is not worth saving yet.
        [[nodiscard]] bool IsChanging() const;

    private:
        bool m_isVisible = false;
        LightingWindow m_lightingWindow;
        PostEffectsWindow m_postEffectsWindow;
        GameplayWindow m_gameplayWindow;
        ControlsWindow m_controlsWindow;
        PlayerWindow m_playerWindow;
        LogWindow m_logWindow;
    };
}
