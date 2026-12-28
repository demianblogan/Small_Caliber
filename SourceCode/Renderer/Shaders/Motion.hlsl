// Draws the depth of the scene and how far every pixel has moved since the last frame.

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

ConstantBuffer<CameraConstants> Camera : register(b1);

struct VertexInput
{
    float3 position : POSITION;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct PixelInput
{
    // Exactly the same as in Mesh.hlsl, or the scene would not fit its own depth.
    precise float4 position : SV_Position;

    // The places in this picture and in the previous one, before the division by w.
    float4 place : PLACE;
    float4 previousPlace : PREVIOUS_PLACE;
};

struct PixelOutput
{
    float2 motion : SV_Target0;
};

PixelInput VertexMain(VertexInput input)
{
    const InstanceData instance = Instances[Batch.firstInstance + input.copy];
    precise const float4 worldPosition = CalculateMeshPlace(instance, input.position, SpotSampler);

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    // The jitter is no movement.
    output.place = output.position - float4(Camera.jitter * output.position.w, 0.0, 0.0);
    const float3 previousShift = CalculateWindShift(instance, worldPosition.xyz, SpotSampler, Ground.previousLargeGusts,
                                                    Ground.previousSmallGusts, Ground.previousTime);
    output.previousPlace = mul(instance.previousPicture, float4(input.position, 1.0)) +
                           mul(Ground.previousViewProjection, float4(previousShift, 0.0));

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
