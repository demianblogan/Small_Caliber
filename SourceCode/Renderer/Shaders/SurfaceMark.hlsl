// Draws what lies flat on the water and on the ground for a while: patches of foam, waves and wet earth.

#include "GroundShape.hlsli"
#include "Lighting.hlsli"
#include "Particle.hlsli"

SamplerState MapSampler : register(s2); // Goes on with the edge behind it

// The same numbers are in SurfaceMark.h.
static const uint FoamKind = 0;
static const uint WaveKind = 1;
static const uint WetGroundKind = 2;

// The same struct is in SurfaceMark.h.
struct SurfaceMark
{
    float2 place;
    float2 halfSize;
    float heading;
    float opacity;
    float seed; // From 0 to 1
    float age;  // From 0 to 1
    uint kind;
    float3 unused;
};

StructuredBuffer<SurfaceMark> Marks : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE;   // On the mark, from -1 to 1
    float2 ground : GROUND; // X and Z in the world
    float sunVisibility : SUN_VISIBILITY;
    float3 lampLight : LAMP_LIGHT;
    nointerpolation float2 halfSize : HALF_SIZE;
    nointerpolation float opacity : OPACITY;
    nointerpolation float seed : SEED;
    nointerpolation float age : AGE;
    nointerpolation uint kind : KIND;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    static const float Lift = 0.02; // Above the surface, in meters

    const SurfaceMark mark = Marks[index];
    const float2 place = GetParticleCorner(corner);
    float sine;
    float cosine;
    sincos(mark.heading, sine, cosine);
    const float2 right = float2(cosine, -sine);
    const float2 forward = float2(-sine, -cosine);
    const float2 ground = mark.place + right * (place.x * mark.halfSize.x) + forward * (place.y * mark.halfSize.y);
    const float height = mark.kind == WetGroundKind ? -ReadGroundDepth(MapSampler, ground) : WaterHeight;
    const float3 worldPosition = float3(ground.x, height + Lift, ground.y);

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.ground = ground;
    output.sunVisibility = CalculateParticleSunVisibility(worldPosition);
    output.lampLight = CalculateLampLight(worldPosition, float3(0.0, 1.0, 0.0));
    output.halfSize = mark.halfSize;
    output.opacity = mark.opacity;
    output.seed = mark.seed;
    output.age = mark.age;
    output.kind = mark.kind;

    return output;
}

// Uneven hills from 0 to 1. The place is in meters, so large marks do not have larger lumps.
float CalculateLumps(float2 place, float seed)
{
    const float2 start = float2(seed * 61.0, seed * 173.0);

    return CalculateHills(start + place * 4.5).x * 0.62 + CalculateHills(start.yx + place * 11.0).x * 0.38;
}

float CalculateFoam(PixelInput input)
{
    // At first a closed patch, then holes grow in it until only flakes are left.
    const float lumps = CalculateLumps(input.place * input.halfSize, input.seed);
    const float body = 1.0 - length(input.place);
    const float level = lumps + body * 0.75 - 0.52 - input.age * 0.62;

    return smoothstep(0.0, 0.07, level) * (1.0 - smoothstep(0.75, 1.0, input.age));
}

float CalculateWave(PixelInput input)
{
    static const float LineWidth = 0.055; // In meters

    const float radius = length(input.place);
    const float2 direction = input.place / max(radius, 0.001);
    const float unevenness = CalculateHills(float2(input.seed * 61.0, input.seed * 173.0) + direction * 1.7).x;
    const float distance = abs(radius - 0.86 - 0.10 * (unevenness - 0.5)) * input.halfSize.x;

    // Not closed, and thinner when it gets older.
    const float gaps = CalculateHills(float2(input.seed * 97.0, input.seed * 31.0) + direction * 2.6).x;
    const float width = LineWidth * (1.0 - 0.6 * input.age);

    return (1.0 - smoothstep(width * 0.5, width, distance)) * smoothstep(0.30, 0.50, gaps + 0.25 * (1.0 - input.age)) *
           (1.0 - input.age) * 0.75;
}

float CalculateWetness(PixelInput input)
{
    const float lumps = CalculateLumps(input.ground, 0.0); // The same for all marks, so they become one strip
    const float2 toEdge = (1.0 - abs(input.place)) * input.halfSize;
    const float edge = min(toEdge.x / 0.10, toEdge.y / 0.06);

    // It dries in spots.
    return smoothstep(0.0, 1.0, edge + lumps - 0.5) * (1.0 - smoothstep(lumps * 0.7, lumps * 0.7 + 0.3, input.age));
}

PixelOutput PixelMain(PixelInput input)
{
    static const float3 WetColor = float3(0.030, 0.020, 0.013);
    static const float WetStrength = 0.62;

    // The same numbers are in Water.hlsl.
    static const float3 FoamColor = float3(0.86, 0.95, 0.95);
    static const float LightShare = 0.62;

    // Foam stays on the water, wet earth outside of it.
    const float waterDepth = ReadGroundDepth(MapSampler, input.ground) + WaterHeight;
    const float waterShare = smoothstep(-0.005, 0.02, waterDepth);

    const float3 up = float3(0.0, 1.0, 0.0);
    const float3 light =
        Sun.color * (Sun.directionToSun.y / Pi * input.sunVisibility) + CalculateSky(up, 1.0) + input.lampLight;

    PixelOutput output;
    if (input.kind == WetGroundKind)
        output.color = float4(WetColor * light, CalculateWetness(input) * WetStrength * (1.0 - waterShare));
    else
        output.color = float4(FoamColor * light * LightShare,
                              (input.kind == WaveKind ? CalculateWave(input) : CalculateFoam(input)) * waterShare);
    output.color.a *= input.opacity;

    return output;
}
