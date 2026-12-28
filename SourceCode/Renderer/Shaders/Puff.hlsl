// Draws soft balls of dust and smoke. Each is a flat square that faces the camera, but it takes the light like a lumpy ball.

#include "Lighting.hlsli"

// The same struct is in Puff.h.
struct Puff
{
    float3 position;
    float radius;
    float3 color;
    float opacity;
    float seed; // From 0 to 1
    float age;  // From 0 to 1
    float2 unused;
};

StructuredBuffer<Puff> Puffs : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // On the square, from -1 to 1
    float sunVisibility : SUN_VISIBILITY;
    nointerpolation float4 color : COLOR;
    nointerpolation float seed : SEED;
    nointerpolation float age : AGE;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// The directions of the picture in the world. The rows of the matrix of the camera point there.
float3 GetRight()
{
    return normalize(Camera.viewProjection[0].xyz);
}

float3 GetUp()
{
    return normalize(Camera.viewProjection[1].xyz);
}

// Two triangles for every puff, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
                                     float2(-1.0, -1.0), float2(1.0, 1.0),  float2(-1.0, 1.0)};

    // A square through the middle would be cut off by the ground in a straight line. So it stands in front of the ball.
    static const float Lift = 0.8;

    const Puff puff = Puffs[index];
    const float3 right = GetRight();
    const float3 up = GetUp();
    const float2 place = Corners[corner];
    const float3 middle = puff.position + cross(right, up) * (puff.radius * Lift);
    const float3 worldPosition = middle + (right * place.x + up * place.y) * puff.radius;

    // The dust is soft, so the shadows of things may be soft on it, too: the corners are enough for them.
    const float3 shadowPosition = puff.position + (right * place.x + up * place.y) * puff.radius;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.sunVisibility =
        CalculateSunVisibility(shadowPosition, float3(0.0, 1.0, 0.0), 0.0, 4, 6) * ReadCloudVisibility(shadowPosition);
    output.color = float4(puff.color, puff.opacity);
    output.seed = puff.seed;
    output.age = puff.age;

    return output;
}

// A number from 0 to 1 that looks random but is always the same for the same corner.
float CalculateRandomNumber(int2 corner)
{
    uint hash = uint(corner.x) * 374761393u + uint(corner.y) * 668265263u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;

    return float(hash & 0xFFFFu) / 65535.0;
}

// Soft random hills from 0 to 1, one for every unit. X is the height, Y and Z say how steep it grows along both axes.
float3 CalculateHills(float2 place)
{
    const int2 corner = int2(floor(place));
    const float2 way = frac(place);
    const float2 share = way * way * (3.0 - 2.0 * way);
    const float2 growth = 6.0 * way * (1.0 - way);

    const float a = CalculateRandomNumber(corner);
    const float b = CalculateRandomNumber(corner + int2(1, 0));
    const float c = CalculateRandomNumber(corner + int2(0, 1));
    const float d = CalculateRandomNumber(corner + int2(1, 1));

    return float3(lerp(lerp(a, b, share.x), lerp(c, d, share.x), share.y), lerp(b - a, d - c, share.y) * growth.x,
                  lerp(c - a, d - b, share.x) * growth.y);
}

PixelOutput PixelMain(PixelInput input)
{
    // How many large and small lumps are on a half of the puff.
    static const float LargeLumps = 1.9;
    static const float SmallLumps = 4.2;

    // How deep the lumps cut into the edge, and how much of the puff is lost at the end of its life.
    static const float LumpDepth = 0.58;
    static const float Fraying = 0.22;

    // How much the lumps turn the surface, and how far the light goes around the ball: dust lets a part of it through.
    static const float LumpSteepness = 0.60;
    static const float Wrap = 0.55;

    const float2 start = float2(input.seed * 61.0, input.seed * 173.0);
    const float3 largeHills = CalculateHills(start + input.place * LargeLumps);
    const float smallHills = CalculateHills(start.yx + input.place * SmallLumps + input.age * 0.8).x;
    const float lumps = largeHills.x * 0.6 + smallHills * 0.4;

    const float distanceFromMiddle = length(input.place);
    const float depth = 1.1 - distanceFromMiddle - (1.0 - lumps) * LumpDepth - input.age * input.age * Fraying;

    // Soft all over, but with a hint of an edge, so that single puffs can be seen in the cloud.
    const float coverage = lerp(smoothstep(-0.05, 0.50, depth), smoothstep(0.0, 0.07, depth), 0.35);

    const float2 side = input.place - largeHills.yz * LumpSteepness;
    const float towardsCamera = sqrt(max(1.0 - distanceFromMiddle * distanceFromMiddle, 0.05));
    const float3 right = GetRight();
    const float3 up = GetUp();
    const float3 normal = normalize(right * side.x + up * side.y + cross(right, up) * towardsCamera);

    const float sunShare = saturate((dot(normal, Sun.directionToSun) + Wrap) / (1.0 + Wrap));
    const float3 light = Sun.color / Pi * (sunShare * input.sunVisibility) + CalculateSky(normal, 1.0);

    PixelOutput output;
    output.color = float4(input.color.rgb * light, input.color.a * coverage);

    return output;
}
