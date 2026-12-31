// Calculates one tick of the waves on the water. Every cell knows its height now and one tick ago, so also how fast it moves.
// The neighbors pull it to their height; that is all that waves need to run, to cross each other and to come back from a bank.

#include "GroundShape.hlsli"
#include "WaterNet.hlsli"

SamplerState MapSampler : register(s2); // Goes on with the edge behind it

// The same struct is in WaterSurface.cpp.
struct StepConstants
{
    uint previousTexture;
    uint nextTexture;
    uint firstPush;
    uint pushCount;
    int2 firstCell;
    int2 previousFirstCell;
    uint isErased;
};

// The same struct is in WaterPush.h.
struct WaterPush
{
    float2 place;
    float radius;
    float speed;
    float foam;
    float balance;
    uint tick;
    float unused;
};

ConstantBuffer<StepConstants> Step : register(b0);
StructuredBuffer<WaterPush> Pushes : register(t0);

static const float TickTime = 1.0 / 60.0; // In seconds

float ReadWaterDepth(int2 cell)
{
    return ReadGroundDepth(MapSampler, (float2(cell) + 0.5) * WaterCellSize) + WaterHeight;
}

bool IsInNet(int2 cell, int2 firstCell)
{
    return all(cell >= firstCell) && all(cell < firstCell + WaterCellCount);
}

// X is the height now, Y one tick ago, both in meters above the calm water, Z is the foam.
float3 ReadCell(int2 cell)
{
    if (Step.isErased != 0 || !IsInNet(cell, Step.previousFirstCell))
        return 0.0;

    const Texture2D<float4> previousTexture = ResourceDescriptorHeap[Step.previousTexture];

    return previousTexture.Load(int3(FindWaterTexel(cell), 0)).xyz;
}

[numthreads(8, 8, 1)] void ComputeMain(uint2 texel : SV_DispatchThreadID)
{
    static const float MinDepth = 0.02; // In meters
    static const float Gravity = 9.8;
    static const float MinSpeed = 0.9; // Of a wave, in meters per second
    static const float MaxSpeed = 2.7; // A faster one would jump over cells, and the numbers would explode
    static const float Smoothing = 0.010;
    static const float MaxHeight = 0.35; // In meters

    const RWTexture2D<float4> nextTexture = ResourceDescriptorHeap[Step.nextTexture];
    const int2 cell = Step.firstCell + FindWaterTexel(int2(texel) - Step.firstCell);
    const float depth = ReadWaterDepth(cell);
    if (depth <= MinDepth)
    {
        nextTexture[texel] = 0.0;
        return;
    }

    // At a bank the water has nothing to pull it, so the wave turns back there.
    const float3 water = ReadCell(cell);
    const float speed = water.x - water.y;
    float pull = 0.0;
    float speedPull = 0.0;
    static const int2 Sides[4] = {int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1)};
    [unroll] for (int side = 0; side < 4; ++side)
    {
        const int2 neighbor = cell + Sides[side];
        if (ReadWaterDepth(neighbor) <= MinDepth)
            continue;

        const float3 other = ReadCell(neighbor);
        pull += other.x - water.x;
        speedPull += other.x - other.y - speed;
    }

    // Waves are slower in shallow water, so they turn towards the banks, and there they lose most of their strength.
    const float waveSpeed = clamp(sqrt(Gravity * depth), MinSpeed, MaxSpeed);
    const float reach = waveSpeed * TickTime / WaterCellSize;
    const float2 toEdge = min(float2(cell - Step.firstCell), float2(Step.firstCell + WaterCellCount - 1 - cell));
    const float atEdge = 1.0 - smoothstep(0.0, 24.0, min(toEdge.x, toEdge.y));
    const float loss = lerp(1.8, 0.6, smoothstep(0.0, 0.30, depth)) + 8.0 * atEdge; // Per second

    float nextSpeed = (speed + speedPull * Smoothing + pull * reach * reach) * exp(-loss * TickTime);
    nextSpeed -= water.x * 0.6 * TickTime * TickTime; // Back to the calm height
    float foam = water.z * exp(-1.5 * TickTime) + max(abs(pull) - 0.05, 0.0) * 0.35;

    const float2 place = (float2(cell) + 0.5) * WaterCellSize;
    for (uint index = Step.firstPush; index < Step.firstPush + Step.pushCount; ++index)
    {
        const WaterPush push = Pushes[index];
        const float2 way = (place - push.place) / push.radius;
        const float squaredDistance = dot(way, way);
        if (squaredDistance > 9.0)
            continue;

        const float share = exp(-squaredDistance);
        nextSpeed += push.speed * (1.0 - push.balance * squaredDistance) * share * TickTime;
        foam += push.foam * share;
    }

    const float height = clamp(water.x + nextSpeed, -MaxHeight, MaxHeight);
    nextTexture[texel] = float4(height, water.x, min(foam, 1.0), 0.0);
}
