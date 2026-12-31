// Draws the prints of tracks into the map of the level, see TrackMap.h. Red is the height of the ground, green and blue are
// the direction in which the grass lies there: the longer, the flatter. Alpha is how much the ground is burnt.

#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same struct is in TrackPrint.h.
struct TrackPrint
{
    float2 middle;
    float2 forward;
    float halfWidth;
    float halfLength;
    float distance;
    float direction;
    float burn;
    float seed;
    float2 unused;
};

// The same struct is in ShaderConstants.h.
struct TrackMapConstants
{
    float2 levelSize; // In meters
};

ConstantBuffer<TrackMapConstants> Constants : register(b0);
StructuredBuffer<TrackPrint> Prints : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // On the print, to the right and forward from its middle, in meters
    nointerpolation uint index : INDEX;
};

struct PixelOutput
{
    float4 color : SV_Target0;

    // How much of the color covers the old one, for each channel by itself.
    float4 coverage : SV_Target1;
};

static const float RimWidth = 0.15;   // Of the earth that is pushed aside, in meters
static const float GrassWidth = 0.14; // So much farther than the track the grass lies, in meters

PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
                                     float2(-1.0, -1.0), float2(1.0, 1.0),  float2(-1.0, 1.0)};

    const TrackPrint print = Prints[index];
    const float2 right = float2(-print.forward.y, print.forward.x);
    const float rim = print.burn > 0.0 ? 0.0 : RimWidth; // A hole has its rim inside of its radius

    PixelInput output;
    output.place = Corners[corner] * float2(print.halfWidth + rim, print.halfLength);
    output.index = index;

    const float2 worldPlace = print.middle + right * output.place.x + print.forward * output.place.y;
    output.position = float4(worldPlace / Constants.levelSize * float2(2.0, -2.0), 0.0, 1.0);

    return output;
}

PixelOutput CalculateHole(TrackPrint print, float2 place, float2 worldPlace)
{
    // As parts of the radius.
    static const float HoleRadius = 0.42;
    static const float RimRadius = 0.62;
    static const float LyingRadius = 0.80;

    // Torn by hills that go around it, so it is no circle.
    const float2 direction = place / max(length(place), 0.001);
    const float2 start = float2(print.seed * 61.0, print.seed * 173.0);
    const float unevenness =
        CalculateHills(start + direction * 1.7).x * 0.6 + CalculateHills(start.yx + direction * 4.3).x * 0.4;
    const float distance = length(place) / print.halfLength + (unevenness - 0.5) * 0.45;

    const float hole = 1.0 - smoothstep(0.0, HoleRadius, distance);
    const float rim = 0.45 * sin(saturate((distance - HoleRadius * 0.8) / (RimRadius - HoleRadius * 0.8)) * 3.14159265);
    const float lying = 1.0 - smoothstep(RimRadius, LyingRadius, distance);

    // Alpha has only four steps. Pixels that jump up and down at random look like the steps between them.
    const float strength = print.burn * (1.0 - smoothstep(0.30, 0.95, distance));
    const float burn = floor(strength * 3.0 + CalculateRandomNumber(int2(floor(worldPlace * 32.0)))) / 3.0;

    PixelOutput output;
    output.color = float4((float3(rim - hole, direction * lying) * 511.0 + 512.0) / 1023.0, 1.0);
    output.coverage = float4(distance < RimRadius ? 1.0 : 0.0, lying, lying, saturate(burn));

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    // Every second link presses deeper: the pattern of single links would be too fine for the height of the camera.
    static const float PatternLength = 0.26; // In meters
    static const float RimHeight = 0.45;     // As a part of the depth

    const TrackPrint print = Prints[input.index];
    if (print.burn > 0.0)
        return CalculateHole(print, input.place, print.middle + input.place);

    const float outside = abs(input.place.x) - print.halfWidth; // Below 0 on the track

    const float link = abs(frac((print.distance + input.place.y) / PatternLength) * 2.0 - 1.0);
    const float depth = lerp(0.45, 1.0, smoothstep(0.25, 0.70, link)) * saturate(-outside / 0.05);
    const float rim = RimHeight * sin(saturate(outside / RimWidth) * 3.14159265);
    const float2 lying = print.forward * print.direction * (outside < 0.0 ? 1.0 : 0.8);
    const float grassCoverage = outside < GrassWidth ? 1.0 : 0.0;

    // From -1..1 to what the channels can hold, see TrackMap.cpp.
    PixelOutput output;
    output.color = float4((float3(rim - depth, lying) * 511.0 + 512.0) / 1023.0, 0.0);
    output.coverage = float4(1.0, grassCoverage, grassCoverage, 0.0);

    return output;
}
