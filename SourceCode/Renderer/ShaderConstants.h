#pragma once

#include "Renderer/HitMark.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace SmallCaliber::Renderer
{
    // What the program gives to the shaders. Every struct has a twin with the same name and the same fields in HLSL.

    // One copy of a mesh. The vertex shader finds it in a buffer by its number.
    struct InstanceData
    {
        // Takes a point of the mesh to its place in the world.
        glm::mat4 world{1.0f};

        // The color of the player, in linear numbers.
        glm::vec3 paintColor{1.0f};

        // See SceneObject.
        float windBend = 0.0f;

        // Takes a point of the mesh to its place in the previous picture.
        glm::mat4 previousPicture{1.0f};

        // 1 hides everything behind the mesh.
        float opacity = 1.0f;

        // See SceneObject.
        float windShare = 1.0f;
        float leafShift = 0.0f; // 0 for a trunk
        float blastBend = 0.0f; // See SceneObject

        float burn = 0.0f; // See SceneObject

        // The marks of the whole object in the buffer of marks, and which node of the model this copy is.
        std::uint32_t firstHitMark = 0;
        std::uint32_t hitMarkCount = 0;
        std::uint32_t node = 0;
    };

    // The same for all copies that are drawn together.
    struct BatchConstants
    {
        // Places in the descriptor heap.
        std::uint32_t colorTexture = 0;
        std::uint32_t surfaceTexture = 0;
        std::uint32_t normalTexture = 0;

        // Where the copies start in the buffer of instances.
        std::uint32_t firstInstance = 0;
    };

    struct CameraConstants
    {
        // Takes a point of the world to its place in the picture.
        glm::mat4 viewProjection{1.0f};
        glm::vec3 position{0.0f};

        // Added to the mip level of textures: below 0 they are sharper.
        float textureBias = 0.0f;

        // By how much the matrix moves the picture, see ConvertJitter().
        glm::vec2 jitter{0.0f};
    };

    // The sun and its shadows.
    struct SunConstants
    {
        // Stands for the shadow map when there are no shadows.
        static constexpr std::uint32_t NoShadowMap = 0xFFFFFFFF;
        static constexpr std::uint32_t NoCloudMap = 0xFFFFFFFF;

        // Takes a point of the world to its place in the shadow map.
        glm::mat4 viewProjection{1.0f};

        glm::vec3 directionToSun{0.0f, 1.0f, 0.0f};

        // A place in the descriptor heap.
        std::uint32_t shadowMap = NoShadowMap;

        // The sizes of the shadow map and of one of its pixels in the world, and the way from its depth 0 to 1. In meters.
        float mapWidth = 0.0f;
        float texelSize = 0.0f;
        float depthRange = 0.0f;

        // A place in the descriptor heap, see ShadowTiles.hlsl. Needed only together with the shadow map.
        std::uint32_t shadowTiles = 0;

        // With the brightness.
        glm::vec3 color{0.0f};

        // A place in the descriptor heap. The map lies over the world like the shadow map.
        std::uint32_t cloudMap = NoCloudMap;
    };

    // So many lamps light a picture at once. More would make every pixel slower.
    inline constexpr std::size_t MaxLampCount = 4;

    // So many holes of shells are seen at once. The ones after them in the scene are left out.
    inline constexpr std::size_t MaxHitMarkCount = 128;

    // The same for the rings of explosions and shots, see ShockWave.
    inline constexpr std::size_t MaxBlastCount = 4;

    // Goes through a buffer: there is no room for it among the numbers that are written right into the command list.
    //
    // A vector must not cross a border of 16 bytes there, so every one is filled up. The colors contain the brightness.
    struct SkyConstants
    {
        glm::vec3 zenithColor{0.0f};
        float unused1 = 0.0f;
        glm::vec3 horizonColor{0.0f};
        float unused2 = 0.0f;
        glm::vec3 groundColor{0.0f};
        float unused3 = 0.0f;

        // How far the wind has moved the clouds along X and Z, in meters.
        glm::vec2 cloudOffset{0.0f};

        // The part of the sun that the clouds take away, from 0 to 1.
        float cloudShadowStrength = 0.0f;

        // The samples of the shadows are turned by this part of a full turn, see CalculateSampleTurn().
        float sampleTurn = 0.0f;

        // 1 if the TAA puts several frames together, otherwise 0.
        std::uint32_t areFramesMixed = 0;

        // By how many meters the edge of a shadow becomes wider with every meter to the thing that throws it.
        float shadowSoftness = 0.0f;

        // Of the lamps below.
        std::uint32_t lampCount = 0;
        float unused4 = 0.0f;

        struct Lamp
        {
            glm::vec3 position{0.0f};
            float unused1 = 0.0f;
            glm::vec3 color{0.0f};
            float unused2 = 0.0f;
        };

        std::array<Lamp, MaxLampCount> lamps;
        std::array<HitMark, MaxHitMarkCount> hitMarks;
    };

    // Goes through a buffer like SkyConstants.
    struct GroundConstants
    {
        // Takes a point of the world to its place in the previous picture.
        glm::mat4 previousViewProjection{1.0f};

        // Places in the descriptor heap.
        std::uint32_t meadowColorTexture = 0;
        std::uint32_t meadowNormalTexture = 0;
        std::uint32_t dirtColorTexture = 0;
        std::uint32_t dirtNormalTexture = 0;
        std::uint32_t sandColorTexture = 0;
        std::uint32_t sandNormalTexture = 0;
        std::uint32_t spotTexture = 0;
        std::uint32_t mapTexture = 0;

        // In meters.
        glm::vec2 mapSize{1.0f};

        // The wind now and in the previous frame, see WindState.
        float time = 0.0f;
        float previousTime = 0.0f;
        glm::vec2 largeGusts{0.0f};
        glm::vec2 smallGusts{0.0f};
        glm::vec2 previousLargeGusts{0.0f};
        glm::vec2 previousSmallGusts{0.0f};

        // A place in the descriptor heap, see TrackMap.
        std::uint32_t trackTexture = 0;

        // 1 if the blades of the grass are drawn, 0 for a flat meadow.
        float volumetricGrass = 1.0f;

        // A place in the descriptor heap, see Water. Not used if there is no water.
        std::uint32_t waterNoiseTexture = 0;

        // Of the rings below.
        std::uint32_t blastCount = 0;

        // The waves on the water, see WaterSurface: a place in the descriptor heap, where the picture is between the last two
        // ticks, and the first cell of the net.
        std::uint32_t waterSurfaceTexture = 0;
        float interpolationFactor = 1.0f;
        glm::ivec2 firstWaterCell{0};

        // X and Z of the middle, the time of the wind at which it began, and the power.
        std::array<glm::vec4, MaxBlastCount> blasts;

        // X and Z of where each of them blows to, see ShockWave. The rest is not used.
        std::array<glm::vec4, MaxBlastCount> blastDirections;
    };

    // For drawing into the map of the tracks.
    struct TrackMapConstants
    {
        glm::vec2 levelSize{1.0f}; // In meters
    };

    // How much of the sky every pixel of the picture sees.
    struct OcclusionConstants
    {
        static constexpr std::uint32_t NoOcclusion = 0xFFFFFFFF;

        // A place in the descriptor heap.
        std::uint32_t occlusionTexture = NoOcclusion;

        // 1 is as in nature, more is darker.
        float strength = 1.0f;
    };

    // For the tape that is drawn over a finished scene. Its depth texture may be smaller than the picture, so the shader
    // compares the depth by itself.
    struct TapeConstants
    {
        static constexpr std::uint32_t NoDepth = 0xFFFFFFFF;

        // From pixels of the picture to pixels of the depth texture.
        glm::vec2 depthScale{1.0f};

        // Of the depth texture, in its pixels. The result of CalculateJitter().
        glm::vec2 depthJitter{0.0f};

        // A place in the descriptor heap. Not needed where the video card compares the depth.
        std::uint32_t depthTexture = NoDepth;
    };

    struct ShadowTilesConstants
    {
        // A place in the descriptor heap.
        std::uint32_t shadowMap = 0;
    };

    struct AmbientOcclusionConstants
    {
        // A place in the descriptor heap. The texture is twice as large as the target of the pass.
        std::uint32_t depthTexture = 0;

        // Things farther away than that do not count. In meters.
        float radius = 1.0f;

        // How far the picture reaches from its middle to the right and up, at a distance of one meter.
        glm::vec2 reach{1.0f};

        // The result of CalculateDepthFactors().
        glm::vec2 depthFactors{0.0f};
    };

    struct AmbientOcclusionBlurConstants
    {
        // A place in the descriptor heap. The texture is as large as the target of the pass.
        std::uint32_t occlusionTexture = 0;
    };

    struct TemporalAntiAliasingConstants
    {
        static constexpr std::uint32_t NoHistory = 0xFFFFFFFF;

        // Places in the descriptor heap. All textures are as large as the picture.
        std::uint32_t sceneTexture = 0;
        std::uint32_t motionTexture = 0;
        std::uint32_t depthTexture = 0;
        std::uint32_t historyTexture = NoHistory;
    };

    struct GlowConstants
    {
        static constexpr std::uint32_t NoDepth = 0xFFFFFFFF;

        // From pixels of the target to pixels of the depth texture.
        glm::vec2 depthScale{1.0f};

        // A place in the descriptor heap, or NoDepth where the video card compares the depth.
        std::uint32_t depthTexture = NoDepth;

        // A place in the descriptor heap. Only for the flames, see FlameNoise.h.
        std::uint32_t noiseTexture = 0;
    };

    struct SoftEffectsConstants
    {
        // From pixels of the picture of the soft effects to pixels of the scene.
        glm::vec2 depthScale{1.0f};

        // Places in the descriptor heap.
        std::uint32_t effectTexture = 0;
        std::uint32_t depthTexture = 0;
    };

    struct BloomBlurConstants
    {
        // To the next pixel along the axis of the pass, in pixels.
        glm::ivec2 direction{1, 0};

        // A place in the descriptor heap. The texture is as large as the target of the pass.
        std::uint32_t lightTexture = 0;
    };

    struct ToneMappingConstants
    {
        static constexpr std::uint32_t NoBloom = 0xFFFFFFFF;

        // A place in the descriptor heap. The texture is as large as the picture.
        std::uint32_t sceneTexture = 0;

        // From 0 to 1, see PostEffectSettings.
        float sharpness = 0.0f;
        float vignette = 0.0f;

        // A place in the descriptor heap, or NoBloom.
        std::uint32_t bloomTexture = NoBloom;

        // Only for a moment after a hit: how dark the edges become, from 0 to 1, and how far the colors drift apart in the
        // corners, see AberrationStrength.
        float shock = 0.0f;
        float aberration = 0.0f;
    };
}
