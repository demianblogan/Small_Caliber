// Draws clods of earth, torn blades of grass, leaves and drops of water that fly through the air or lie on the ground.

#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same numbers are in DebrisPiece.h.
static const uint ClodKind = 0;
static const uint LeafKind = 2;
static const uint DropKind = 3;

// The same struct is in DebrisPiece.h.
struct DebrisPiece
{
    float3 position;
    float radius;
    float3 color;
    float turn; // In the picture, in radians
    float seed; // From 0 to 1
    uint kind;
    float2 unused;
};

StructuredBuffer<DebrisPiece> Pieces : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE;               // On the piece, about from -1 to 1
    nointerpolation float2 turn : TURN; // The sine and the cosine
    nointerpolation float3 color : COLOR;
    nointerpolation float seed : SEED;
    nointerpolation uint kind : KIND;
    nointerpolation float sunVisibility : SUN_VISIBILITY;
    nointerpolation float3 lampLight : LAMP_LIGHT;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

float2x2 GetTurn(float2 sineAndCosine)
{
    return float2x2(sineAndCosine.y, -sineAndCosine.x, sineAndCosine.x, sineAndCosine.y);
}

PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    // Room for the smooth edge.
    static const float Margin = 1.35;

    const DebrisPiece piece = Pieces[index];
    const float2 place = GetParticleCorner(corner) * Margin;

    PixelInput output;
    sincos(piece.turn, output.turn.x, output.turn.y);

    // In front of its middle, so that the ground does not cut off a half of it.
    const float2 turnedPlace = mul(GetTurn(output.turn), place);
    const float3 worldPosition = piece.position + ConvertToWorld(float3(turnedPlace, 1.0)) * piece.radius;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.color = piece.color;
    output.seed = piece.seed;
    output.kind = piece.kind;
    output.sunVisibility = CalculateParticleSunVisibility(piece.position);
    output.lampLight = CalculateLampLight(piece.position, float3(0.0, 1.0, 0.0));

    return output;
}

// Negative inside of the figure.
float CalculateDistanceToEdge(PixelInput input)
{
    // As a part of the length.
    static const float ShredWidth = 0.28;
    static const float LeafWidth = 0.55;

    if (input.kind == DropKind)
        return length(input.place) - 0.9;

    if (input.kind != ClodKind)
        return abs(input.place.x) - (input.kind == LeafKind ? LeafWidth : ShredWidth) * (1.0 - input.place.y * input.place.y);

    // An uneven circle: the hills are read along a small circle, so they fit together where it closes.
    const float2 direction = input.place / max(length(input.place), 0.001);
    const float unevenness = CalculateHills(float2(input.seed * 61.0, input.seed * 173.0) + direction * 1.6).x;

    return length(input.place) - (0.72 + 0.28 * unevenness);
}

PixelOutput PixelMain(PixelInput input)
{
    static const float ShredWrap = 0.5;

    // How much of the pixel the piece covers, as in Mark.hlsl. Pieces are only a few pixels large, so this matters.
    const float edgeDistance = CalculateDistanceToEdge(input);
    const float pixelSize = max(length(float2(ddx(edgeDistance), ddy(edgeDistance))), 1e-5);
    const float coverage = saturate(0.5 - edgeDistance / pixelSize);

    float3 normal = float3(0.0, 1.0, 0.0);
    float sunShare = saturate((dot(normal, Sun.directionToSun) + ShredWrap) / (1.0 + ShredWrap));
    if (input.kind == ClodKind)
    {
        const float2 side = mul(GetTurn(input.turn), input.place);
        normal = ConvertToWorld(normalize(float3(side, sqrt(max(1.0 - dot(side, side), 0.05)))));
        sunShare = saturate(dot(normal, Sun.directionToSun));
    }
    const float3 light = Sun.color / Pi * (sunShare * input.sunVisibility) + CalculateSky(normal, 1.0) + input.lampLight;

    PixelOutput output;
    output.color = float4(input.color * light, coverage);

    return output;
}
