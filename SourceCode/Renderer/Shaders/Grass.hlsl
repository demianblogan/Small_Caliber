// Draws the grass and the flowers of the meadow with their light: thick round blades in plain colors, as in a
// cartoon.

#include "GrassShape.hlsli"
#include "Lighting.hlsli"

struct PixelInput
{
    // Exactly the same as in GrassMotion.hlsl, or the grass would not fit its own depth.
    precise float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
    float3 normal : NORMAL;
    float3 color : COLOR;

    // Between the blades it is dark: 0 at the ground, 1 where all light arrives.
    float openness : OPENNESS;

    // How far a point of a blossom is from its middle. 1 for a blade.
    float petalDistance : PETAL_DISTANCE;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

float3 CalculateBladeColor(Plant plant, float share)
{
    static const float3 Lime = float3(0.108, 0.258, 0.037);
    static const float3 Green = float3(0.073, 0.207, 0.033);
    static const float3 Deep = float3(0.050, 0.163, 0.034);

    // Every blade has one of three greens, and large areas are lighter or darker than others.
    const float tone = plant.moreRandom.y + (plant.spots.r - plant.spots.g) * 0.35;
    const float3 color = tone > 0.62 ? Lime : tone > 0.22 ? Green : Deep;

    // Pressed blades have lost some of their freshness.
    return color * lerp(0.88, 1.06, share) * lerp(1.0, 0.60, plant.pressed);
}

float3 GetPetalColor(Plant plant)
{
    static const float3 Colors[4] = {float3(0.70, 0.70, 0.64), float3(0.70, 0.46, 0.05), float3(0.62, 0.24, 0.32),
                                     float3(0.70, 0.70, 0.64)};

    return Colors[uint(plant.moreRandom.y * 4.0) & 3];
}

PixelInput VertexMain(uint vertex : SV_VertexID, uint tile : SV_InstanceID)
{
    PixelInput output = (PixelInput)0; // All corners of a triangle in one point: nothing is drawn

    const Plant plant = GetPlant(vertex, tile);
    if (!plant.isThere)
        return output;

    const float2 lean = plant.lean + CalculateSway(plant, Ground.largeGusts, Ground.smallGusts, Ground.time);
    const PlantVertex corner = GetPlantVertex(plant, lean);
    precise const float3 worldPosition = corner.place;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.worldPosition = worldPosition;
    output.normal = corner.normal;

    const float share = plant.isFlower ? 1.0 : GetBladeShare(plant);
    output.color = plant.isFlower ? GetPetalColor(plant) : CalculateBladeColor(plant, share);
    output.openness = lerp(0.50, 1.0, smoothstep(0.0, 0.7, share));
    output.petalDistance = plant.isFlower ? length(GetPetalPlace(plant)) : 1.0;

    return output;
}

// How much of the sky things such as tanks and walls leave free. That the blades hide it from each other is already in their
// color, so only a part of the darkness is taken. And no edge has to stay sharp here, unlike in ReadOcclusion().
float ReadSoftOcclusion(float2 pixel)
{
    static const float Share = 0.5;

    if (Occlusion.occlusionTexture == NoOcclusion)
        return 1.0;

    const Texture2D<float2> occlusionTexture = ResourceDescriptorHeap[Occlusion.occlusionTexture];
    float2 size;
    occlusionTexture.GetDimensions(size.x, size.y);
    const float visibility = occlusionTexture.SampleLevel(PlaceSampler, pixel * 0.5 / size, 0.0).x;

    return lerp(1.0, pow(saturate(visibility), Occlusion.strength), Share);
}

PixelOutput PixelMain(PixelInput input)
{
    static const float3 FlowerHeartColor = float3(0.90, 0.42, 0.02);
    static const float FlowerHeartRadius = 0.36;

    // The sky reaches a standing blade from all sides. So the grass stays green in the shadow, too.
    static const float SkyStrength = 1.5;

    const float3 normal = normalize(input.normal);
    const float3 toView = normalize(Camera.position - input.worldPosition);
    const float3 color = input.petalDistance < FlowerHeartRadius ? FlowerHeartColor : input.color;

    // The light goes softly around the blade, so it looks round and not hard.
    static const float Wrap = 0.70;
    const float sunShare = saturate((dot(normal, Sun.directionToSun) + Wrap) / (1.0 + Wrap));
    const float gloss = pow(saturate(dot(normal, normalize(toView + Sun.directionToSun))), 20.0) * 0.015;

    // A few points are enough for the shadows of tanks and walls. The normal is the one of the ground: the round side of a
    // blade is already in the light above.
    const float sunVisibility = CalculateSunVisibility(input.worldPosition, float3(0.0, 1.0, 0.0), input.position.xy, 4, 6) *
                                ReadCloudVisibility(input.worldPosition);
    const float3 skyLight =
        color * CalculateSky(normal, 1.0) * (input.openness * SkyStrength * ReadSoftOcclusion(input.position.xy));
    const float3 sunLight = (color / Pi * sunShare + gloss) * Sun.color * (sunVisibility * input.openness);

    PixelOutput output;
    output.color = float4(skyLight + sunLight, 1.0);

    return output;
}
