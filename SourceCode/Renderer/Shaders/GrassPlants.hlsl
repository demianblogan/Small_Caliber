// Calculates every blade and every flower of the seen tiles once in a frame: where it stands, how it looks and how the wind
// bends it. A blade has 13 vertices and is drawn twice, so doing this in the vertex shaders would mean the same work again and
// again.
//
// Nothing is stored for a plant from frame to frame: random numbers that belong to its place in the world say how it looks. So
// the same blade comes out every time.

#include "GrassPlant.hlsli"
#include "GroundShape.hlsli"
#include "ShockWave.hlsli"
#include "Wind.hlsli"

SamplerState SpotSampler : register(s0);  // Repeats the texture
SamplerState PlaceSampler : register(s2); // Goes on with the edge of the map behind it

// The tiles that are seen, by their place in a row and in a column.
StructuredBuffer<int2> GrassTiles : register(t0);
RWStructuredBuffer<GrassPlant> GrassPlants : register(u0);

static const float GrassTileLength = 2.0;  // In meters, as in GrassData.h
static const float GrassHeight = 0.70;     // In meters
static const float BladeHalfWidth = 0.085; // In meters, at the root
static const float StalkHalfWidth = 0.045; // Of a few stalks of stubble together
static const float FlowerRadius = 0.13;    // In meters
static const float SpotsLength = 64.0;     // In meters, as in Ground.hlsl

// What only the calculation needs to know of a blade or a flower.
struct Plant
{
    bool isFlower;
    bool isThere;      // Not on earth and sand
    bool isStubble;    // Left on a field after the harvest
    float2 root;       // On the ground, in meters
    float depth;       // How far the ground is dug out at the root, in meters
    float height;      // In meters
    float size;        // 1 in the middle of the meadow, less at its edge
    float2 lean;       // How far the tip leans to +X and +Z without wind, for a height of 1
    float pressed;     // 1 where a track has pressed it down
    float burn;        // 1 where an explosion has burnt it
    float2 side;       // The direction of its width on the ground
    float4 random;     // From 0 to 1
    float4 moreRandom; // From 0 to 1
    float3 spots;      // The spots of the ground at the root
};

// Four random numbers for every place of a grid.
float4 GetRandomNumbers(int2 cell)
{
    const uint2 place = uint2(cell + 32768);
    const uint seed = place.x * 1597334673u ^ place.y * 3812015801u;
    uint4 value = uint4(seed, seed * 16807u, seed * 48271u, seed * 69621u);
    value ^= value >> 15;
    value *= 2246822519u;
    value ^= value >> 13;
    value *= 3266489917u;
    value ^= value >> 16;

    return float4(value & 0xFFFFFF) / 16777216.0;
}

// Lays the plant down where a track has driven over it.
void PressPlant(inout Plant plant)
{
    const float2 lying = ReadTracks(PlaceSampler, plant.root).yz;
    plant.pressed = saturate(length(lying));

    // Nothing is left of a flower.
    if (plant.isFlower && plant.pressed > 0.3)
        plant.isThere = false;

    // A blade beside the track would hang over it and hide it. The track has pushed it aside, so it stands upright.
    const float2 hanging = ReadTracks(PlaceSampler, plant.root + plant.lean * (plant.height * 0.6)).yz;
    const float pushed = saturate(length(hanging)) * (1.0 - plant.pressed);
    plant.lean *= 1.0 - 0.8 * pushed;
    plant.height *= 1.0 - 0.25 * pushed;

    // Not quite parallel, or it would look combed.
    if (plant.pressed > 0.05)
    {
        const float2 along = lying / plant.pressed;
        const float2 across = float2(-along.y, along.x);
        const float2 flat = (along + across * ((plant.random.w - 0.5) * 1.1)) * (3.5 + 2.0 * plant.moreRandom.y);
        plant.lean = lerp(plant.lean, flat, plant.pressed);
        plant.side = normalize(float2(-plant.lean.y, plant.lean.x));

        // Broken and pushed into the earth, so less of them is seen.
        plant.height *= 1.0 - 0.45 * plant.pressed;
        plant.size *= 1.0 - 0.25 * plant.pressed;
    }
}

// Near an explosion most blades are gone, and of the others short black ones are left.
void BurnPlant(inout Plant plant)
{
    plant.burn = ReadBurn(PlaceSampler, plant.root);
    if (plant.burn > (plant.isFlower ? 0.1 : 0.35 + 0.60 * plant.moreRandom.x))
        plant.isThere = false;

    plant.height *= 1.0 - 0.55 * plant.burn;
    plant.size *= 1.0 - 0.25 * plant.burn;
}

// A field is mown in rows from the left to the right.
float2 FindPlaceInRow(uint index, int2 tile, float4 random)
{
    static const uint RowsPerTile = 5;
    static const uint StalksPerRow = BladesPerTile / RowsPerTile;

    const uint row = min(index / StalksPerRow, RowsPerTile - 1);
    const float2 share =
        float2((index % StalksPerRow + random.x) / StalksPerRow, (row + 0.5 + (random.y - 0.5) * 0.3) / RowsPerTile);
    const float2 place = (tile + share) * GrassTileLength;

    return place + float2(0.0, sin(place.x * 0.35) * 0.10); // No machine drives quite straight
}

// Short, stiff and golden.
void MakeStubble(inout Plant plant)
{
    plant.isStubble = true;
    plant.lean = (plant.random.zw - 0.5) * 0.7;
    plant.height = 0.26 * plant.size * (0.7 + 0.6 * plant.moreRandom.z);
}

// The number counts through the whole tile.
Plant CreatePlant(uint number, int2 tile)
{
    Plant plant;
    plant.isFlower = number >= BladesPerTile;
    const uint index = plant.isFlower ? number - BladesPerTile : number;

    // One plant in every cell of a grid, somewhere in the cell.
    const uint perSide = plant.isFlower ? FlowersPerSide : BladesPerSide;
    const int2 cell = tile * int(perSide) + int2(index % perSide, index / perSide);
    plant.random = GetRandomNumbers(cell + (plant.isFlower ? 15013 : 0));
    plant.moreRandom = GetRandomNumbers(cell + 7919);
    plant.root = (cell + plant.random.xy) * (GrassTileLength / perSide);

    const Texture2D<float4> mapTexture = ResourceDescriptorHeap[Ground.mapTexture];
    const bool isOnField = mapTexture.SampleLevel(PlaceSampler, plant.root / Ground.mapSize + 0.5, 0.0).a > 0.5;
    if (isOnField)
        plant.root = FindPlaceInRow(index, tile, plant.random);

    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    plant.spots = spotTexture.SampleLevel(SpotSampler, plant.root / SpotsLength, 0.0).rgb;

    // Towards the edge of the meadow the blades become smaller.
    const float4 map = mapTexture.SampleLevel(PlaceSampler, plant.root / Ground.mapSize + 0.5, 0.0);
    const float meadow = 1.0 - max(map.r, map.g);
    plant.depth = map.b * MaxGroundDepth;
    plant.isThere = meadow >= 0.25 + 0.35 * plant.random.z;
    plant.size = lerp(0.6, 1.0, smoothstep(0.35, 0.9, meadow));

    // All blades lean to about the same side, like combed hair. The side changes a little from place to place.
    static const float MainDirection = -1.0; // From +X to +Z: away from the camera and to the right, so blades look long
    const float angle = MainDirection + (plant.spots.b - 0.5) * 1.0 + (plant.random.w - 0.5) * 0.9;
    const float2 direction = float2(cos(angle), sin(angle));
    plant.side = float2(-direction.y, direction.x);
    plant.lean = direction * (0.45 + 0.50 * plant.moreRandom.y);
    plant.height = GrassHeight * plant.size * (0.75 + 0.40 * plant.moreRandom.z);

    if (plant.isFlower)
    {
        // They grow in groups, rather where the meadow is fresh, and look out of the grass.
        plant.isThere = plant.isThere && plant.random.z < 1.3 - 1.1 * plant.spots.r - 1.3 * plant.spots.b;
        plant.lean = direction * 0.20;
        plant.height = GrassHeight * (0.95 + 0.25 * plant.moreRandom.z);
    }

    plant.isStubble = false;
    if (isOnField)
    {
        MakeStubble(plant);
        plant.isThere = plant.isThere && !plant.isFlower && map.a > 0.5;
    }

    PressPlant(plant);
    BurnPlant(plant);

    return plant;
}

// How far the wind and the blasts bend the plant at a moment, added to its lean. The arguments come from Wind.h.
float2 CalculateSway(Plant plant, float2 largeGusts, float2 smallGusts, float time)
{
    static const float Strength = 0.40;

    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    const float gust = CalculateGust(spotTexture, SpotSampler, plant.root, largeGusts, smallGusts);
    const float trembling = sin(time * (1.6 + 1.2 * plant.random.x) + plant.moreRandom.y * 6.2831853);

    const float2 wind = (WindDirection * (0.12 + 1.05 * gust) + plant.side * (trembling * (0.06 + 0.16 * gust))) * Strength;

    const float softness = plant.isStubble ? 0.25 : 1.0;

    return (wind + CalculateBlast(plant.root, time)) * (softness * (1.0 - 0.95 * plant.pressed));
}

float3 CalculateBladeColor(Plant plant)
{
    static const float3 Lime = float3(0.108, 0.258, 0.037);
    static const float3 Green = float3(0.073, 0.207, 0.033);
    static const float3 Deep = float3(0.050, 0.163, 0.034);

    // Every blade has one of three greens, and large areas are lighter or darker than others.
    const float tone = plant.moreRandom.y + (plant.spots.r - plant.spots.g) * 0.35;
    float3 color = tone > 0.62 ? Lime : tone > 0.22 ? Green : Deep;

    static const float3 LightStraw = float3(0.56, 0.37, 0.12);
    static const float3 DarkStraw = float3(0.40, 0.235, 0.060);
    if (plant.isStubble)
        color = lerp(DarkStraw, LightStraw, plant.moreRandom.y);

    // Pressed blades have lost some of their freshness.
    static const float3 SootColor = float3(0.020, 0.017, 0.012);

    return lerp(color * lerp(1.0, 0.60, plant.pressed), SootColor, smoothstep(0.0, 0.7, plant.burn));
}

float3 GetPetalColor(Plant plant)
{
    static const float3 Colors[4] = {float3(0.70, 0.70, 0.64), float3(0.70, 0.46, 0.05), float3(0.62, 0.24, 0.32),
                                     float3(0.70, 0.70, 0.64)};

    return Colors[uint(plant.moreRandom.y * 4.0) & 3];
}

// One group for every tile.
[numthreads(PlantsPerTile, 1, 1)] void ComputeMain(uint tileIndex : SV_GroupID, uint number : SV_GroupThreadID)
{
    const Plant plant = CreatePlant(number, GrassTiles[tileIndex]);

    GrassPlant result = (GrassPlant)0;
    if (plant.isThere)
    {
        result.root = float3(plant.root.x, -plant.depth, plant.root.y);
        result.height = plant.height;
        result.lean = plant.lean + CalculateSway(plant, Ground.largeGusts, Ground.smallGusts, Ground.time);
        result.previousLean =
            plant.lean + CalculateSway(plant, Ground.previousLargeGusts, Ground.previousSmallGusts, Ground.previousTime);
        result.side = plant.side;
        result.radius = plant.isFlower ? FlowerRadius * (0.8 + 0.4 * plant.moreRandom.x) * plant.size
                                       : (plant.isStubble ? StalkHalfWidth : BladeHalfWidth) * plant.size *
                                             (0.85 + 0.35 * plant.moreRandom.w);
        result.turn = plant.random.x;
        result.color = plant.isFlower ? GetPetalColor(plant) : CalculateBladeColor(plant);
    }
    GrassPlants[tileIndex * PlantsPerTile + number] = result;
}
