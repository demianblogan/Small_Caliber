#pragma once

#include "Renderer/LightingSettings.h"
#include "Renderer/PostEffectSettings.h"
#include "UI/AudioSettings.h"
#include "UI/ControlSettings.h"
#include "UI/DisplaySettings.h"
#include "UI/EditorSettings.h"
#include "UI/GameplaySettings.h"
#include "UI/GraphicsSettings.h"
#include "UI/LogWindow.h"

namespace SmallCaliber::UI
{
    // Everything that is kept between two runs of the game.
    struct Settings
    {
        DisplaySettings display;
        GraphicsSettings graphics;
        Renderer::LightingSettings lighting;
        Renderer::PostEffectSettings postEffects;
        GameplaySettings gameplay;
        ControlSettings controls;
        AudioSettings audio;
        LogWindowSettings logWindow;
        EditorSettings editor;

        bool operator==(const Settings&) const = default;
    };
}
