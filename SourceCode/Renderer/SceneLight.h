#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // The main light: the sun, or the moon at night.
    struct SunLight
    {
        // Lower, the shadows become endless, and the shadow map cannot hold them.
        static constexpr float MinHeightInDegrees = 10.0f;
        static constexpr float MaxHeightInDegrees = 90.0f;

        // Over the horizon.
        float heightInDegrees = 60.0f;

        // Where it stands, as on a compass: 0 is the far side of the level (the top of the screen), 90 is the right side.
        float headingInDegrees = 0.0f;

        // In linear numbers from 0 to 1. The brightness makes light of it, which can be much brighter than white.
        glm::vec3 color{1.0f};
        float brightness = 3.0f;

        friend bool operator==(const SunLight&, const SunLight&) = default;
    };

    // The light that comes from everywhere else, also into the shadows, and is reflected by metal and paint. The colors are in
    // linear numbers from 0 to 1.
    struct SkyLight
    {
        glm::vec3 zenithColor{0.2f}; // Straight above
        glm::vec3 horizonColor{0.4f};
        glm::vec3 groundColor{0.1f}; // What the ground throws back from below
        float brightness = 1.0f;

        friend bool operator==(const SkyLight&, const SkyLight&) = default;
    };

    // Large soft shadows that move slowly over the level.
    struct CloudLight
    {
        // How much of the sun the clouds take away, in percent. 0 is a clear sky.
        int shadowStrength = 0;

        friend bool operator==(const CloudLight&, const CloudLight&) = default;
    };

    // The light of a level. The time of day and the weather are seen in it.
    struct SceneLight
    {
        SunLight sun;
        SkyLight sky;
        CloudLight clouds;

        friend bool operator==(const SceneLight&, const SceneLight&) = default;
    };

    // The result has the length 1.
    [[nodiscard]] glm::vec3 CalculateDirectionToSun(const SunLight& sun);

    // The clouds repeat after this many meters, much more than a level is long. The shader has the same number.
    constexpr float CloudPatternSize = 1536.0f;

    // How far the wind has moved the clouds along X and Z, in meters. It starts again after the size of the pattern, so the
    // numbers stay small and exact however long the level is played.
    [[nodiscard]] glm::vec2 CalculateCloudOffset(double secondsSinceStart);
}
