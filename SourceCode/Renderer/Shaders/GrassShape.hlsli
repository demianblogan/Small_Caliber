// Where the blades and the flowers of the meadow stand and how the wind moves them, for all shaders that draw them.
//
// Nothing is stored for a blade: random numbers that belong to its place in the world say how it looks. So the same blade
// comes out in every frame and in every pass.

#include "GroundShape.hlsli"

SamplerState SpotSampler : register(s0);  // Repeats the texture
SamplerState PlaceSampler : register(s2); // Goes on with the edge of the map behind it

// The tiles that are seen, by their place in a row and in a column.
StructuredBuffer<int2> GrassTiles : register(t0);

// The same numbers are in GrassData.h.
static const float GrassTileLength = 2.0; // In meters
static const uint BladesPerSide = 9;
static const uint SidesPerBlade = 4;
static const uint RingsPerBlade = 3;
static const uint VerticesPerBlade = SidesPerBlade * RingsPerBlade + 1;
static const uint FlowersPerSide = 2;
static const uint VerticesPerFlower = 19;

static const float GrassHeight = 0.70;     // In meters
static const float BladeHalfWidth = 0.085; // In meters, at the root
static const float FlowerRadius = 0.13;    // In meters
static const float SpotsLength = 64.0;     // In meters, as in Ground.hlsl

// A blade or a flower.
struct Plant
{
    bool isFlower;
    bool isThere;      // Not on earth and sand
    uint vertex;       // The number of the vertex in the plant
    float2 root;       // On the ground, in meters
    float height;      // In meters
    float size;        // 1 in the middle of the meadow, less at its edge
    float2 lean;       // How far the tip leans to +X and +Z, for a height of 1
    float pressed;     // 1 where a track has pressed it down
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

// The vertex number counts through the whole tile: first all blades, then all flowers.
Plant GetPlant(uint vertex, uint tileIndex)
{
    static const uint BladeVertexCount = BladesPerSide * BladesPerSide * VerticesPerBlade;

    Plant plant;
    plant.isFlower = vertex >= BladeVertexCount;
    const uint firstVertex = plant.isFlower ? BladeVertexCount : 0;
    const uint vertexCount = plant.isFlower ? VerticesPerFlower : VerticesPerBlade;
    const uint index = (vertex - firstVertex) / vertexCount;
    plant.vertex = (vertex - firstVertex) % vertexCount;

    // One plant in every cell of a grid, somewhere in the cell.
    const uint perSide = plant.isFlower ? FlowersPerSide : BladesPerSide;
    const int2 cell = GrassTiles[tileIndex] * int(perSide) + int2(index % perSide, index / perSide);
    plant.random = GetRandomNumbers(cell + (plant.isFlower ? 15013 : 0));
    plant.moreRandom = GetRandomNumbers(cell + 7919);
    plant.root = (cell + plant.random.xy) * (GrassTileLength / perSide);

    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    plant.spots = spotTexture.SampleLevel(SpotSampler, plant.root / SpotsLength, 0.0).rgb;

    // Towards the edge of the meadow the blades become smaller.
    const Texture2D<float4> mapTexture = ResourceDescriptorHeap[Ground.mapTexture];
    const float2 map = mapTexture.SampleLevel(PlaceSampler, plant.root / Ground.mapSize + 0.5, 0.0).rg;
    const float meadow = 1.0 - max(map.r, map.g);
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

    PressPlant(plant);

    return plant;
}

// How far the wind bends the plant at a moment, added to its lean. The arguments come from Wind.h.
float2 CalculateSway(Plant plant, float2 largeGusts, float2 smallGusts, float time)
{
    static const float Strength = 0.40;
    static const float2 Direction = float2(0.92, 0.39);

    // How many meters the texture covers. The same numbers are in Wind.cpp.
    static const float LargeGustLength = 110.0;
    static const float SmallGustLength = 43.0;

    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    const float large = spotTexture.SampleLevel(SpotSampler, plant.root / LargeGustLength - largeGusts, 0.0).b;
    const float small = spotTexture.SampleLevel(SpotSampler, plant.root / SmallGustLength - smallGusts, 0.0).b;
    const float gust = smoothstep(0.25, 0.8, large * 0.65 + small * 0.35);
    const float trembling = sin(time * (1.6 + 1.2 * plant.random.x) + plant.moreRandom.y * 6.2831853);

    return (Direction * (0.12 + 1.05 * gust) + plant.side * (trembling * (0.06 + 0.16 * gust))) * Strength *
           (1.0 - 0.95 * plant.pressed);
}

// How far up the blade the vertex is, from 0 to 1.
float GetBladeShare(Plant plant)
{
    static const float RingShares[RingsPerBlade + 1] = {0.0, 0.50, 0.88, 1.0};

    return RingShares[plant.vertex / SidesPerBlade];
}

// A place in the blossom: the middle is 0, the ends of the six petals are 1 away from it.
float2 GetPetalPlace(Plant plant)
{
    if (plant.vertex == 0)
        return 0.0;

    // Two vertices at the end of every petal and one between two petals.
    const uint rim = plant.vertex - 1;
    const float angle = (rim / 18.0 + plant.random.x) * 6.2831853;

    return float2(cos(angle), -sin(angle)) * (rim % 3 == 0 ? 0.55 : 1.0);
}

struct PlantVertex
{
    float3 place; // In the world
    float3 normal;
};

PlantVertex GetPlantVertex(Plant plant, float2 lean)
{
    // The longer the way to the side, the lower is the tip: a blade does not become longer.
    const float shrink = 1.0 / sqrt(1.0 + dot(lean, lean));
    const float3 root = float3(plant.root.x, 0.0, plant.root.y);
    const float3 tip = root + float3(lean.x, 1.0, lean.y) * (plant.height * shrink);

    PlantVertex result;
    if (plant.isFlower)
    {
        const float2 petal = GetPetalPlace(plant);
        const float radius = FlowerRadius * (0.8 + 0.4 * plant.moreRandom.x) * plant.size;
        result.place = tip + float3(petal.x, -dot(lean, petal) * 0.4, petal.y) * radius;
        result.normal = normalize(float3(petal.x * 0.6 + lean.x * 0.4, 1.0, petal.y * 0.6 + lean.y * 0.4));

        return result;
    }

    // A curve that starts upright and bends over.
    const float share = GetBladeShare(plant);
    const float3 bend = root + float3(lean.x * 0.18 * shrink, min(0.6, shrink * 1.25), lean.y * 0.18 * shrink) * plant.height;
    const float3 middle = lerp(lerp(root, bend, share), lerp(bend, tip, share), share);
    const float3 along = normalize(lerp(bend - root, tip - bend, share));

    // Around it lies a ring, a little flatter than a circle. It becomes narrow towards the round tip.
    const float3 flatSide = float3(plant.side.x, 0.0, plant.side.y);
    const float3 right = normalize(flatSide - along * dot(flatSide, along));
    const float3 front = cross(along, right);
    const float angle = (plant.vertex % SidesPerBlade + 0.5) / SidesPerBlade * 6.2831853;
    const bool isTip = plant.vertex == VerticesPerBlade - 1;
    const float radius = isTip ? 0.0
                               : BladeHalfWidth * plant.size * (0.85 + 0.35 * plant.moreRandom.w) * (1.0 - 0.25 * share) *
                                     sqrt(1.0 - share * share * share) * 1.2;
    result.place = middle + (right * cos(angle) + front * (sin(angle) * 0.8)) * radius;
    result.normal = isTip ? along : normalize(right * cos(angle) + front * sin(angle) + along * (share * share * 0.6));

    return result;
}
