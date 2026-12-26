#pragma once

namespace SmallCaliber::Renderer
{
    // How the scene is lit.
    struct LightingSettings
    {
        static constexpr int MaxShadowSoftness = 400;
        static constexpr int MaxOcclusionStrength = 300;
        static constexpr int MinOcclusionRadius = 30;
        static constexpr int MaxOcclusionRadius = 400;

        bool areShadowsOn = true; // Of the sun

        // In percent: at 0 the edges are sharp.
        int shadowSoftness = 100;

        // Less light of the sky in corners and under things. The strength is in percent: 100 is as in nature. Things farther
        // away than the radius, in centimeters, do not count.
        bool isOcclusionOn = true;
        int occlusionStrength = 120;
        int occlusionRadius = 150;

        bool operator==(const LightingSettings&) const = default;
    };
}
