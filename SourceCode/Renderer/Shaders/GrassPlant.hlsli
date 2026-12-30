// A blade or a flower of the meadow. GrassPlants.hlsl calculates all of them once in a frame, and the shaders that draw them
// read them.

// The same numbers are in GrassData.h.
static const uint BladesPerSide = 9;
static const uint SidesPerBlade = 4;
static const uint RingsPerBlade = 3;
static const uint VerticesPerBlade = SidesPerBlade * RingsPerBlade + 1;
static const uint FlowersPerSide = 2;
static const uint VerticesPerFlower = 19;
static const uint BladesPerTile = BladesPerSide * BladesPerSide;
static const uint PlantsPerTile = BladesPerTile + FlowersPerSide * FlowersPerSide;

// In a tile the blades come first and then the flowers. GrassPlants.h knows the size.
struct GrassPlant
{
    float3 root;         // On the ground, in the world
    float height;        // In meters. 0 if nothing grows there
    float2 lean;         // How far the tip leans to +X and +Z with the wind, for a height of 1
    float2 previousLean; // The same in the last frame
    float2 side;         // The direction of its width on the ground
    float radius;        // Half of the width of a blade at the root or of a blossom, in meters
    float turn;          // Of the blossom, from 0 to 1
    float3 color;
    float unused;
};
