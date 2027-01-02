#pragma once

#include "Renderer/AntiAliasing.h"

namespace SmallCaliber::Renderer
{
    // What is done with the finished picture of the scene.
    struct PostEffectSettings
    {
        // In percent. At 0 the picture stays as it is. Gives back what the anti-aliasing softens, so it is used only together
        // with it, see GetUsedSharpness().
        int sharpness = 90;

        // The same with DLSS. Its picture is sharp already, and more sharpening shows dots at its edges.
        int sharpnessWithDLSS = 0;

        // Whether the corners of the picture are darker, see VignetteStrength.
        bool isVignetteOn = true;

        // Whether fire has a haze of light around it: flashes, explosions, sparks and the trace of a shell. Nothing else has
        // one, no matter how bright it is.
        bool isBloomOn = true;

        // Whether red and blue drift apart for a moment when the player is hit. Some people do not like it.
        bool isChromaticAberrationOn = true;

        bool operator==(const PostEffectSettings&) const = default;
    };

    // The part of their light that the corners of the picture lose.
    inline constexpr float VignetteStrength = 0.9f;

    // How far red and blue move away from green in the corners at the strongest shock, as a part of the size of the picture.
    inline constexpr float AberrationStrength = 0.007f;

    // Without anti-aliasing the picture is sharp enough, and sharpening would only show the steps at the edges more clearly.
    // So the chosen value is kept, but not used: 0.
    [[nodiscard]] constexpr int GetUsedSharpness(const PostEffectSettings& settings, AntiAliasing antiAliasing) noexcept
    {
        switch (antiAliasing)
        {
            case AntiAliasing::Off:
                return 0;
            case AntiAliasing::DLSS:
                return settings.sharpnessWithDLSS;
            default:
                return settings.sharpness;
        }
    }
}
