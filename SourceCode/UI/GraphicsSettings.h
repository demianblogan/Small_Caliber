#pragma once

#include "Renderer/AntiAliasing.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/FSRPreset.h"

namespace SmallCaliber::UI
{
    // What the picture is made of. The menu of the player will have the same page.
    struct GraphicsSettings
    {
        Renderer::AntiAliasing antiAliasing = Renderer::AntiAliasing::TAA;

        // Each is used only with its own kind of anti-aliasing.
        Renderer::FSRPreset FSRQuality = Renderer::FSRPreset::Quality;
        Renderer::DLSSPreset DLSSQuality = Renderer::DLSSPreset::Quality;

        // Otherwise the meadow is flat, which is much faster.
        bool isGrassVolumetric = true;

        bool operator==(const GraphicsSettings&) const = default;
    };
}
