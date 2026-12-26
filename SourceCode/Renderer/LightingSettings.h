#pragma once

namespace SmallCaliber::Renderer
{
    // How the scene is lit.
    struct LightingSettings
    {
        bool areShadowsOn = true; // Of the sun

        bool operator==(const LightingSettings&) const = default;
    };
}
