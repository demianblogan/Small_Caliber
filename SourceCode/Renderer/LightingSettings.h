#pragma once

namespace SmallCaliber::Renderer
{
    // How the scene is lit.
    struct LightingSettings
    {
        static constexpr int MaxShadowSoftness = 400;

        bool areShadowsOn = true; // Of the sun

        // In percent: at 0 the edges are sharp.
        int shadowSoftness = 100;

        bool operator==(const LightingSettings&) const = default;
    };
}
