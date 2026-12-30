// Draws only the depth of the grass, when nothing needs its motion. So there is no pixel shader. With the TAA, FSR or DLSS
// GrassMotion.hlsl takes its place.

#include "GrassShape.hlsli"

// The same struct is in ShaderConstants.h.
struct CameraConstants
{
    // Takes a point of the world to its place in the picture.
    float4x4 viewProjection;
    float3 position;

    // Added to the mip level of textures: below 0 they are sharper.
    float textureBias;

    // By how much the picture is moved, see Jitter.h.
    float2 jitter;
};

ConstantBuffer<CameraConstants> Camera : register(b1);

struct VertexOutput
{
    // Exactly the same as in Grass.hlsl, or the grass would not fit its own depth.
    precise float4 position : SV_Position;
};

VertexOutput VertexMain(uint vertex : SV_VertexID, uint tile : SV_InstanceID)
{
    VertexOutput output = (VertexOutput)0; // All corners of a triangle in one point: nothing is drawn

    const Plant plant = GetPlant(vertex, tile);
    if (!plant.isThere)
        return output;

    const float2 lean = plant.lean + CalculateSway(plant, Ground.largeGusts, Ground.smallGusts, Ground.time);
    output.position = mul(Camera.viewProjection, float4(GetPlantVertex(plant, lean).place, 1.0));

    return output;
}
