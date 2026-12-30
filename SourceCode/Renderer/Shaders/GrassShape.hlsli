// How the blades and the flowers of the meadow are built out of their vertices, for all shaders that draw them. All of them
// must find exactly the same places, or the grass would not fit its own depth.

#include "GrassPlant.hlsli"

// Of all tiles that are seen, one tile after the other.
StructuredBuffer<GrassPlant> GrassPlants : register(t0);

// A vertex of the tile: first come those of all blades, then those of all flowers.
struct PlantCorner
{
    GrassPlant plant;
    bool isFlower;
    uint vertex; // The number of the vertex in the plant
};

PlantCorner GetPlantCorner(uint vertex, uint tileIndex)
{
    static const uint BladeVertexCount = BladesPerTile * VerticesPerBlade;

    PlantCorner corner;
    corner.isFlower = vertex >= BladeVertexCount;
    const uint firstVertex = corner.isFlower ? BladeVertexCount : 0;
    const uint vertexCount = corner.isFlower ? VerticesPerFlower : VerticesPerBlade;
    const uint index = (vertex - firstVertex) / vertexCount;
    corner.vertex = (vertex - firstVertex) % vertexCount;
    corner.plant = GrassPlants[tileIndex * PlantsPerTile + (corner.isFlower ? BladesPerTile : 0) + index];

    return corner;
}

// How far up the blade the vertex is, from 0 to 1.
float GetBladeShare(PlantCorner corner)
{
    static const float RingShares[RingsPerBlade + 1] = {0.0, 0.50, 0.88, 1.0};

    return RingShares[corner.vertex / SidesPerBlade];
}

// A place in the blossom: the middle is 0, the ends of the six petals are 1 away from it.
float2 GetPetalPlace(PlantCorner corner)
{
    if (corner.vertex == 0)
        return 0.0;

    // Two vertices at the end of every petal and one between two petals.
    const uint rim = corner.vertex - 1;
    const float angle = (rim / 18.0 + corner.plant.turn) * 6.2831853;

    return float2(cos(angle), -sin(angle)) * (rim % 3 == 0 ? 0.55 : 1.0);
}

struct PlantVertex
{
    float3 place; // In the world
    float3 normal;
};

// The lean is that of this frame or of the last one.
PlantVertex GetPlantVertex(PlantCorner corner, float2 lean)
{
    const GrassPlant plant = corner.plant;

    // The longer the way to the side, the lower is the tip: a blade does not become longer.
    const float shrink = 1.0 / sqrt(1.0 + dot(lean, lean));
    const float3 tip = plant.root + float3(lean.x, 1.0, lean.y) * (plant.height * shrink);

    PlantVertex result;
    if (corner.isFlower)
    {
        const float2 petal = GetPetalPlace(corner);
        result.place = tip + float3(petal.x, -dot(lean, petal) * 0.4, petal.y) * plant.radius;
        result.normal = normalize(float3(petal.x * 0.6 + lean.x * 0.4, 1.0, petal.y * 0.6 + lean.y * 0.4));

        return result;
    }

    // A curve that starts upright and bends over.
    const float share = GetBladeShare(corner);
    const float3 bend =
        plant.root + float3(lean.x * 0.18 * shrink, min(0.6, shrink * 1.25), lean.y * 0.18 * shrink) * plant.height;
    const float3 middle = lerp(lerp(plant.root, bend, share), lerp(bend, tip, share), share);
    const float3 along = normalize(lerp(bend - plant.root, tip - bend, share));

    // Around it lies a ring, a little flatter than a circle. It becomes narrow towards the round tip.
    const float3 flatSide = float3(plant.side.x, 0.0, plant.side.y);
    const float3 right = normalize(flatSide - along * dot(flatSide, along));
    const float3 front = cross(along, right);
    const float angle = (corner.vertex % SidesPerBlade + 0.5) / SidesPerBlade * 6.2831853;
    const bool isTip = corner.vertex == VerticesPerBlade - 1;
    const float radius = isTip ? 0.0 : plant.radius * (1.0 - 0.25 * share) * sqrt(1.0 - share * share * share) * 1.2;
    result.place = middle + (right * cos(angle) + front * (sin(angle) * 0.8)) * radius;
    result.normal = isTip ? along : normalize(right * cos(angle) + front * sin(angle) + along * (share * share * 0.6));

    return result;
}
