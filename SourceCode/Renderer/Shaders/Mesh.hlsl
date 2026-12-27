static const float Pi = 3.14159265;

// The same structs are in ShaderConstants.h.
struct InstanceData
{
    // Takes a point of the mesh to its place in the world.
    float4x4 world;

    // The color of the player.
    float3 paintColor;
    float unused;

    // Takes a point of the mesh to its place in the previous picture.
    float4x4 previousPicture;
};

struct BatchConstants
{
    // Places in the descriptor heap.
    uint colorTexture;
    uint surfaceTexture;
    uint normalTexture;

    // Where the copies start in the buffer of instances.
    uint firstInstance;
};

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

    // By how many meters the edge of a shadow becomes wider with every meter to the thing that throws it.
    float softness;

    // With the brightness.
    float3 color;

    // A place in the descriptor heap, or NoCloudMap.
    uint cloudMap;
};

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
    float3 unused4;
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

ConstantBuffer<BatchConstants> Batch : register(b0);
ConstantBuffer<CameraConstants> Camera : register(b1);
ConstantBuffer<SunConstants> Sun : register(b2);
ConstantBuffer<SkyConstants> Sky : register(b3);
ConstantBuffer<OcclusionConstants> Occlusion : register(b4);
StructuredBuffer<InstanceData> Instances : register(t0);
SamplerState SurfaceSampler : register(s0);
SamplerComparisonState ShadowSampler : register(s1);

struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 texCoord : TEXCOORD;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct PixelInput
{
    // Exactly the same as in Motion.hlsl, or the scene would not fit its own depth.
    precise float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
    float3 worldNormal : NORMAL;
    float4 worldTangent : TANGENT;
    float2 texCoord : TEXCOORD;
    nointerpolation float3 paintColor : PAINT_COLOR;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(VertexInput input)
{
    const InstanceData instance = Instances[Batch.firstInstance + input.copy];
    precise const float4 worldPosition = mul(instance.world, float4(input.position, 1.0));

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    output.worldPosition = worldPosition.xyz;
    // TODO(Renderer): a mesh that is stretched and turned at once needs its own matrix for normals.
    output.worldNormal = mul((float3x3)instance.world, input.normal);
    output.worldTangent = float4(mul((float3x3)instance.world, input.tangent.xyz), input.tangent.w);
    output.texCoord = input.texCoord;
    output.paintColor = instance.paintColor;

    return output;
}

// The normal texture tells how small dents turn the surface. Its red axis goes along the tangent and green along the
// bitangent. The third axis, straight out, is not in a compressed texture: it follows from the length, which is always 1.
float3 CalculateNormal(PixelInput input)
{
    const Texture2D<float4> normalTexture = ResourceDescriptorHeap[Batch.normalTexture];
    const float2 slope = normalTexture.SampleBias(SurfaceSampler, input.texCoord, Camera.textureBias).xy * 2.0 - 1.0;
    const float3 detail = float3(slope, sqrt(saturate(1.0 - dot(slope, slope))));

    const float3 normal = normalize(input.worldNormal);
    // Between the corners of a triangle the tangent is not exactly at a right angle to the normal.
    const float3 tangent = normalize(input.worldTangent.xyz - normal * dot(normal, input.worldTangent.xyz));
    const float3 bitangent = cross(normal, tangent) * input.worldTangent.w;

    return normalize(tangent * detail.x + bitangent * detail.y + normal * detail.z);
}

// The light that comes from a direction when there is no sun in it. With the blur 0 it is what a mirror shows; with the blur 1
// it is collected from the whole half of the world around the direction, as a surface without any gloss does it.
float3 CalculateSky(float3 direction, float blur)
{
    const float height = saturate(direction.y);
    const float skyShare = lerp(smoothstep(-0.1, 0.1, direction.y), 0.5 + 0.5 * direction.y, blur);
    const float zenithShare = lerp(height, lerp(0.42, 0.67, height), blur); // The averages for a wall and for the ground

    return lerp(Sky.groundColor, lerp(Sky.horizonColor, Sky.zenithColor, zenithShare), skyShare);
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

    // From meters to places in the shadow map.
    const float2 mapScale = float2(1.0, -1.0) / Sun.mapWidth;
    const float2x2 turn = CalculateDiskTurn(pixel);
    const Texture2D<float> shadowMap = ResourceDescriptorHeap[Sun.shadowMap];

    // Instead of every point, the things that are multiplied with it are turned: the scale of the map and the slope.
    const float2x2 pointToMap = float2x2(turn[0] * mapScale.x, turn[1] * mapScale.y);
    const float2 turnedSlope = mul(slope, turn);

    const float searchRadius = max(MaxDistance * Sun.softness, Sun.texelSize * 1.5);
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

    const float filterRadius = clamp(distanceSum / blockerCount * Sun.softness, Sun.texelSize * 1.2, searchRadius);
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

// The TAA puts the points of several frames together, so a frame needs fewer.
float CalculateSunVisibility(float3 worldPosition, float3 normal, float2 pixel)
{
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

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float4> colorTexture = ResourceDescriptorHeap[Batch.colorTexture];
    const Texture2D<float4> surfaceTexture = ResourceDescriptorHeap[Batch.surfaceTexture];

    // The color texture holds everything that is not paint, its alpha is the amount of paint.
    const float4 color = colorTexture.SampleBias(SurfaceSampler, input.texCoord, Camera.textureBias);
    const float3 baseColor = color.rgb + color.a * input.paintColor;
    const float3 surface = surfaceTexture.SampleBias(SurfaceSampler, input.texCoord, Camera.textureBias).rgb;
    const float occlusion = surface.r * ReadOcclusion(input.position);
    const float roughness = max(surface.g, 0.08); // A perfect mirror would show the sun as a point smaller than a pixel
    const float metalness = surface.b;

    const float3 normal = CalculateNormal(input);
    const float3 toView = normalize(Camera.position - input.worldPosition);
    const float3 halfway = normalize(toView + Sun.directionToSun);
    const float normalToLight = saturate(dot(normal, Sun.directionToSun));
    const float normalToView = max(dot(normal, toView), 0.001);

    // Metal reflects in its own color and has no other light; everything else reflects 4 % without a color.
    const float3 diffuseColor = baseColor * (1.0 - metalness);
    const float3 reflectance = lerp(0.04, baseColor, metalness);

    const float3 sunFresnel = reflectance + (1.0 - reflectance) * pow(1.0 - saturate(dot(toView, halfway)), 5.0);
    const float3 sunReflection =
        CalculateReflection(normalToLight, normalToView, saturate(dot(normal, halfway)), roughness, sunFresnel);
    const float sunVisibility = CalculateSunVisibility(input.worldPosition, normalize(input.worldNormal), input.position.xy) *
                                ReadCloudVisibility(input.worldPosition);
    const float3 sunLight =
        ((1.0 - sunFresnel) * diffuseColor / Pi + sunReflection) * Sun.color * (normalToLight * sunVisibility);

    // A rough surface does not become a mirror even at a flat angle.
    const float3 flatReflectance = max(1.0 - roughness, reflectance);
    const float3 skyFresnel = reflectance + (flatReflectance - reflectance) * pow(1.0 - normalToView, 5.0);
    const float3 skyLight =
        (diffuseColor * CalculateSky(normal, 1.0) + skyFresnel * CalculateSky(reflect(-toView, normal), roughness)) *
        occlusion;

    PixelOutput output;
    output.color = float4(sunLight + skyLight, 1.0);

    return output;
}
