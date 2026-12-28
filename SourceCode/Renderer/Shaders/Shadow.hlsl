// Draws the scene as the sun sees it, or half transparent meshes as the camera sees them. Only the depth is kept, so there is
// no pixel shader.

#include "MeshShape.hlsli"

SamplerState SpotSampler : register(s0); // Repeats the texture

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

ConstantBuffer<CameraConstants> View : register(b1);

struct VertexInput
{
    float3 position : POSITION;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct VertexOutput
{
    // Exactly the same as in Mesh.hlsl.
    precise float4 position : SV_Position;
};

VertexOutput VertexMain(VertexInput input)
{
    const InstanceData instance = Instances[Batch.firstInstance + input.copy];
    precise const float4 worldPosition = CalculateMeshPlace(instance, input.position, SpotSampler);

    VertexOutput output;
    output.position = mul(View.viewProjection, worldPosition);

    return output;
}
