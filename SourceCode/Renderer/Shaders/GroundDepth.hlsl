// Draws only the depth of the ground, when nothing needs its motion. So there is no pixel shader. With the TAA, FSR or DLSS
// GroundMotion.hlsl takes its place.

#include "GroundSurface.hlsli"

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
    // Exactly the same as in Ground.hlsl, or the ground would not fit its own depth.
    precise float4 position : SV_Position;
};

VertexOutput VertexMain(uint vertex : SV_VertexID, uint piece : SV_InstanceID)
{
    precise const float4 worldPosition = float4(GetGroundVertex(vertex, piece), 1.0);

    VertexOutput output;
    output.position = mul(Camera.viewProjection, worldPosition);

    return output;
}
