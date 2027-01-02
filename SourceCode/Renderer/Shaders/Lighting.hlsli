// The light of the scene, for every shader whose surfaces take it. The including file must not use the registers b1 to b4,
// s0 and s1 for anything else.

static const float Pi = 3.14159265;

// The same structs are in ShaderConstants.h.
struct CameraConstants
{
    // Takes a point of the world to its place in the picture.
    float4x4 viewProjection;
    float3 position;

    // Added to the mip level of textures: below 0 they are sharper.
    float textureBias;

    // By how much the picture is moved, see Jitter.h.
    float2 jitter;
};

struct SunConstants
{
    // Takes a point of the world to its place in the shadow map.
    float4x4 viewProjection;
    float3 directionToSun;

    // A place in the descriptor heap, or NoShadowMap.
    uint shadowMap;

    // The sizes of the shadow map and of one of its pixels in the world, and the way from its depth 0 to 1. In meters.
    float mapWidth;
    float texelSize;
    float depthRange;

    // A place in the descriptor heap, see ShadowTiles.hlsl.
    uint shadowTiles;

    // With the brightness.
    float3 color;

    // A place in the descriptor heap, or NoCloudMap.
    uint cloudMap;
};

// Something small that gives light. The color contains the brightness.
struct Lamp
{
    float3 position;
    float unused1;
    float3 color;
    float unused2;
};

static const uint MaxLampCount = 4;

// The same struct is in HitMark.h. See Damage.hlsli.
struct HitMark
{
    float3 position;
    float radius;
    uint node;
    float seed;
    float burnt;
    float unused;
};

static const uint MaxHitMarkCount = 128;

// The colors contain the brightness.
struct SkyConstants
{
    float3 zenithColor;
    float unused1;
    float3 horizonColor;
    float unused2;
    float3 groundColor;
    float unused3;

    // How far the wind has moved the clouds along X and Z, in meters.
    float2 cloudOffset;

    // The part of the sun that the clouds take away, from 0 to 1.
    float cloudShadowStrength;

    // The samples of the shadows are turned by this part of a full turn. With the TAA it differs
    // in every frame, so that fewer samples are enough.
    float sampleTurn;

    // 1 if the TAA puts several frames together, otherwise 0.
    uint areFramesMixed;

    // By how many meters the edge of a shadow becomes wider with every meter to the thing that throws it.
    float shadowSoftness;

    // Of the lamps below.
    uint lampCount;
    float unused4;

    Lamp lamps[MaxLampCount];
    HitMark hitMarks[MaxHitMarkCount];
};

struct OcclusionConstants
{
    // A place in the descriptor heap, or NoOcclusion.
    uint occlusionTexture;

    // 1 is as in nature, more is darker.
    float strength;
};

static const uint NoShadowMap = 0xFFFFFFFF;
static const uint NoCloudMap = 0xFFFFFFFF;
static const uint NoOcclusion = 0xFFFFFFFF;

ConstantBuffer<CameraConstants> Camera : register(b1);
ConstantBuffer<SunConstants> Sun : register(b2);
ConstantBuffer<SkyConstants> Sky : register(b3);
ConstantBuffer<OcclusionConstants> Occlusion : register(b4);
SamplerState SurfaceSampler : register(s0);
SamplerComparisonState ShadowSampler : register(s1);

// The light that comes from a direction when there is no sun in it. With the blur 0 it is what a mirror shows; with the blur 1
// it is collected from the whole half of the world around the direction, as a surface without any gloss does it.
float3 CalculateSky(float3 direction, float blur)
{
    const float height = saturate(direction.y);
    const float skyShare = lerp(smoothstep(-0.1, 0.1, direction.y), 0.5 + 0.5 * direction.y, blur);
    const float zenithShare = lerp(height, lerp(0.42, 0.67, height), blur); // The averages for a wall and for the ground

    return lerp(Sky.groundColor, lerp(Sky.horizonColor, Sky.zenithColor, zenithShare), skyShare);
}

// The light of all lamps that reaches a surface. A flame is large, so it lights surfaces a little that are turned away.
float3 CalculateLampLight(float3 worldPosition, float3 normal)
{
    static const float Wrap = 0.4;
    static const float FlameSize = 1.5; // In square meters: the light does not grow without end near the lamp

    // Most of the time nothing burns.
    float3 light = 0.0;
    [branch] if (Sky.lampCount == 0) return light;

    // All lamps in any case, the missing ones are black: a loop whose end is not known is slower than four times this.
    [unroll] for (uint index = 0; index < MaxLampCount; ++index)
    {
        const float3 way = Sky.lamps[index].position - worldPosition;
        const float distanceSquared = dot(way, way);
        const float share = max(dot(normal, way) / sqrt(distanceSquared + 0.01) * (1.0 - Wrap) + Wrap, 0.0);
        light += Sky.lamps[index].color * (share / (distanceSquared + FlameSize));
    }

    return light;
}

// How far a point of the spiral below is from the middle.
float GetDiskPointDistance(int index, int count)
{
    return sqrt((index + 0.5) / count);
}

// Points that are spread evenly over a circle with the radius 1, in a spiral.
float2 GetDiskPoint(int index, int count)
{
    static const float GoldenAngle = 2.39996323;
    const float angle = index * GoldenAngle;

    return float2(cos(angle), sin(angle)) * GetDiskPointDistance(index, count);
}

// Turns the points by another angle in every pixel. A few points then give fine grain instead of visible steps. With the TAA
// the angle also changes in every frame, and the grain disappears.
float2x2 CalculateDiskTurn(float2 pixel)
{
    const float noise = 52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715)));
    const float angle = 2.0 * Pi * frac(noise + Sky.sampleTurn);
    float sine;
    float cosine;
    sincos(angle, sine, cosine);

    return float2x2(cosine, -sine, sine, cosine);
}

// The part of the sun that reaches a point: 0 in the shadow, 1 outside of it. The normal is the one of the triangle.
//
// The sun is not a point, so the edge of a shadow is the softer, the farther away is the thing that throws it. First we look
// how far that is, then the shadow map is averaged over a circle that grows with this distance.
//
// The numbers of points must be known when the shader is compiled.
float CalculateSunVisibility(float3 worldPosition, float3 normal, float2 pixel, int searchPointCount, int filterPointCount)
{
    // In meters. The edges of things that are farther away than that do not become softer any more.
    static const float MaxDistance = 6.0;
    static const float Bias = 0.03;

    // The circle around a point next to a wall touches the wall, also at its sunny side, where there is no shadow. The wall is
    // low there. So a thing counts only if it is this many times farther from the point towards the sun than to the side.
    static const float MinSteepness = 3.0;

    if (Sun.shadowMap == NoShadowMap)
        return 1.0;

    // The back side is in its own shadow, whatever the normal texture says.
    const float normalToSun = dot(normal, Sun.directionToSun);
    if (normalToSun <= 0.0)
        return 0.0;

    // A pixel of the shadow map covers a small area, but has only one depth. Without a step out of the surface it would
    // throw a shadow on itself.
    const float3 position = worldPosition + normal * (Sun.texelSize * 1.5);
    const float3 place = mul(Sun.viewProjection, float4(position, 1.0)).xyz;
    const float2 texCoord = place.xy * float2(0.5, -0.5) + 0.5;

    // How much nearer to the sun the surface comes with every meter to the right and up in the shadow map.
    const float3 mapRight = Sun.viewProjection[0].xyz * (Sun.mapWidth * 0.5);
    const float3 mapUp = Sun.viewProjection[1].xyz * (Sun.mapWidth * 0.5);
    const float2 slope = -float2(dot(normal, mapRight), dot(normal, mapUp)) / max(normalToSun, 0.15);

    // Most of the ground lies in the open: nothing near the ray to the sun is higher. The tiles say it at once, and the search
    // below would find nothing either. The four tiles around the point reach half a tile far.
    // At the border of the map some of them come from the other side, which does no harm.
    static const float TileSize = 16.0; // In pixels of the shadow map, the same number is in RenderSystem.cpp
    const float searchRadius = max(MaxDistance * Sky.shadowSoftness, Sun.texelSize * 1.5);
    [branch] if (searchRadius < (TileSize * 0.5 - 1.0) * Sun.texelSize)
    {
        const Texture2D<float> tiles = ResourceDescriptorHeap[Sun.shadowTiles];
        const float4 depths = tiles.GatherRed(SurfaceSampler, texCoord);
        const float distance = (max(max(depths.x, depths.y), max(depths.z, depths.w)) - place.z) * Sun.depthRange;
        if (distance + max(length(slope) - MinSteepness, 0.0) * searchRadius <= Bias)
            return 1.0;
    }

    // From meters to places in the shadow map.
    const float2 mapScale = float2(1.0, -1.0) / Sun.mapWidth;
    const float2x2 turn = CalculateDiskTurn(pixel);
    const Texture2D<float> shadowMap = ResourceDescriptorHeap[Sun.shadowMap];

    // Instead of every point, the things that are multiplied with it are turned: the scale of the map and the slope.
    const float2x2 pointToMap = float2x2(turn[0] * mapScale.x, turn[1] * mapScale.y);
    const float2 turnedSlope = mul(slope, turn);

    const float2x2 searchToTexels = pointToMap * (searchRadius * Sun.mapWidth / Sun.texelSize);
    const float2 middleTexel = texCoord * (Sun.mapWidth / Sun.texelSize);
    const float2 searchSlope = turnedSlope * searchRadius;
    float distanceSum = 0.0;
    int blockerCount = 0;
    [unroll] for (int searchIndex = 0; searchIndex < searchPointCount; ++searchIndex)
    {
        const float2 diskPoint = GetDiskPoint(searchIndex, searchPointCount);
        const float blockerDepth = shadowMap.Load(int3(middleTexel + mul(searchToTexels, diskPoint), 0));
        const float blockerDistance = (blockerDepth - place.z) * Sun.depthRange - dot(diskPoint, searchSlope);
        if (blockerDistance > Bias + GetDiskPointDistance(searchIndex, searchPointCount) * MinSteepness * searchRadius)
        {
            distanceSum += blockerDistance;
            ++blockerCount;
        }
    }

    if (blockerCount == 0)
        return 1.0;

    const float filterRadius = clamp(distanceSum / blockerCount * Sky.shadowSoftness, Sun.texelSize * 1.2, searchRadius);
    const float2x2 filterToMap = pointToMap * filterRadius;
    const float2 filterSlope = turnedSlope * (filterRadius / Sun.depthRange);
    const float filterSteepness = MinSteepness * filterRadius / Sun.depthRange;
    const float filterDepth = place.z + Bias / Sun.depthRange;
    float visibility = 0.0;
    [unroll] for (int filterIndex = 0; filterIndex < filterPointCount; ++filterIndex)
    {
        const float2 diskPoint = GetDiskPoint(filterIndex, filterPointCount);
        const float depth =
            filterDepth + GetDiskPointDistance(filterIndex, filterPointCount) * filterSteepness + dot(diskPoint, filterSlope);
        visibility += shadowMap.SampleCmpLevelZero(ShadowSampler, texCoord + mul(filterToMap, diskPoint), depth);
    }

    return visibility / filterPointCount;
}

// The TAA puts the points of several frames together, so a frame needs fewer. Between leaves nobody sees the grain of a few
// points, and in a forest almost every pixel has to search.
float CalculateSunVisibility(float3 worldPosition, float3 normal, float2 pixel, bool isLeaf)
{
    [branch] if (isLeaf) return CalculateSunVisibility(worldPosition, normal, pixel, 4, 6);

    if (Sky.areFramesMixed != 0)
        return CalculateSunVisibility(worldPosition, normal, pixel, 6, 8);

    return CalculateSunVisibility(worldPosition, normal, pixel, 12, 20);
}

// How much of the sky a pixel sees past the things around it, see AmbientOcclusion.hlsl. The texture has half the size of the
// picture, so four of its pixels are put together, without those that belong to another surface.
float ReadOcclusion(float4 position)
{
    if (Occlusion.occlusionTexture == NoOcclusion)
        return 1.0;

    const Texture2D<float2> occlusionTexture = ResourceDescriptorHeap[Occlusion.occlusionTexture];
    int2 size;
    occlusionTexture.GetDimensions(size.x, size.y);

    // The smoothing has moved the middle of every pixel by half a pixel of the picture.
    const float2 place = (position.xy - 1.5) * 0.5;
    const int2 corner = int2(floor(place));
    const float2 share = place - corner;
    const float4 shares =
        float4((1.0 - share.x) * (1.0 - share.y), share.x * (1.0 - share.y), (1.0 - share.x) * share.y, share.x * share.y);

    float visibility = 0.0;
    float weightSum = 0.0;
    [unroll] for (int index = 0; index < 4; ++index)
    {
        const int2 texel = clamp(corner + int2(index & 1, index >> 1), 0, size - 1);
        const float2 visibilityAndDistance = occlusionTexture.Load(int3(texel, 0));

        // SV_Position.w is the distance from the camera in meters.
        const float weight = (shares[index] + 0.001) * max(1.0 - abs(visibilityAndDistance.y - position.w) * 4.0, 0.001);
        visibility += visibilityAndDistance.x * weight;
        weightSum += weight;
    }

    return pow(saturate(visibility / weightSum), Occlusion.strength);
}

// The part of the sun that the clouds let through to a point.
float ReadCloudVisibility(float3 worldPosition)
{
    if (Sun.cloudMap == NoCloudMap)
        return 1.0;

    const Texture2D<float> cloudMap = ResourceDescriptorHeap[Sun.cloudMap];
    const float2 place = mul(Sun.viewProjection, float4(worldPosition, 1.0)).xy;

    return cloudMap.SampleLevel(SurfaceSampler, place * float2(0.5, -0.5) + 0.5, 0.0);
}

// How much light a surface reflects like a mirror, the model that glTF uses (GGX). "Reflectance" is the part that is
// reflected when one looks straight at the surface; at a flat angle everything reflects more.
float3 CalculateReflection(float normalToLight, float normalToView, float normalToHalf, float roughness, float3 fresnel)
{
    const float alpha = roughness * roughness;
    const float alphaSquared = alpha * alpha;
    const float spread = normalToHalf * normalToHalf * (alphaSquared - 1.0) + 1.0;
    const float distribution = alphaSquared / (Pi * spread * spread);

    // Tiny bumps hide a part of each other. This already contains the division by 4 * normalToLight * normalToView.
    const float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    const float visibility = 0.25 / ((normalToLight * (1.0 - k) + k) * (normalToView * (1.0 - k) + k));

    return distribution * visibility * fresnel;
}

// A point that is seen, with everything that decides how it reflects light.
struct Surface
{
    float3 position; // In the world
    float3 color;
    float3 normal;

    // Without small dents, for the shadows.
    float3 shapeNormal;

    float roughness;
    float metalness;

    // Which part of the light reaches the point past the small shapes of the surface itself, from 0 to 1.
    float skyVisibility;
    float sunVisibility;

    bool isLeaf; // Also a needle or the bark of a tree
};

// The light that comes from the surface to the camera. The place is SV_Position.
float3 CalculateLight(Surface surface, float4 place)
{
    const float roughness =
        max(surface.roughness, 0.08); // A perfect mirror would show the sun as a point smaller than a pixel
    const float3 normal = surface.normal;
    const float3 toView = normalize(Camera.position - surface.position);
    const float3 halfway = normalize(toView + Sun.directionToSun);
    const float normalToLight = saturate(dot(normal, Sun.directionToSun));
    const float normalToView = max(dot(normal, toView), 0.001);

    // Metal reflects in its own color and has no other light; everything else reflects 4 % without a color.
    const float3 diffuseColor = surface.color * (1.0 - surface.metalness);
    const float3 reflectance = lerp(0.04, surface.color, surface.metalness);

    const float3 sunFresnel = reflectance + (1.0 - reflectance) * pow(1.0 - saturate(dot(toView, halfway)), 5.0);
    const float3 sunReflection =
        CalculateReflection(normalToLight, normalToView, saturate(dot(normal, halfway)), roughness, sunFresnel);
    const float sunVisibility = CalculateSunVisibility(surface.position, surface.shapeNormal, place.xy, surface.isLeaf) *
                                ReadCloudVisibility(surface.position) * surface.sunVisibility;
    const float3 sunLight =
        ((1.0 - sunFresnel) * diffuseColor / Pi + sunReflection) * Sun.color * (normalToLight * sunVisibility);

    // A rough surface does not become a mirror even at a flat angle.
    const float3 flatReflectance = max(1.0 - roughness, reflectance);
    const float3 skyFresnel = reflectance + (flatReflectance - reflectance) * pow(1.0 - normalToView, 5.0);
    const float3 skyLight =
        (diffuseColor * CalculateSky(normal, 1.0) + skyFresnel * CalculateSky(reflect(-toView, normal), roughness)) *
        (surface.skyVisibility * ReadOcclusion(place));

    return sunLight + skyLight + diffuseColor * CalculateLampLight(surface.position, normal);
}
