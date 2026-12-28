// Draws the depth of the ground and how far every pixel of it has moved since the last frame, as Motion.hlsl does it for
// meshes.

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

struct PixelInput
{
    // Exactly the same as in Ground.hlsl, or the ground would not fit its own depth.
    precise float4 position : SV_Position;

    // The places in this picture and in the previous one, before the division by w.
    float4 place : PLACE;
    float4 previousPlace : PREVIOUS_PLACE;
};

struct PixelOutput
{
    float2 motion : SV_Target0;
};

PixelInput VertexMain(uint vertex : SV_VertexID, uint piece : SV_InstanceID)
{
    precise const float4 worldPosition = float4(GetGroundVertex(vertex, piece), 1.0);

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    // The jitter is no movement.
    output.place = output.position - float4(Camera.jitter * output.position.w, 0.0, 0.0);
    output.previousPlace = mul(Ground.previousViewProjection, worldPosition);

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    // From this place to the previous one, as a part of the picture: (1, 1) is the way from the upper left corner to the lower
    // right one.
    const float2 way = input.previousPlace.xy / input.previousPlace.w - input.place.xy / input.place.w;

    PixelOutput output;
    output.motion = way * float2(0.5, -0.5);

    return output;
}
