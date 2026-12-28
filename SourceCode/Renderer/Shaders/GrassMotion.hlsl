// Draws the depth of the grass and how far the wind and the camera have moved every pixel of it since the last frame, as
// Motion.hlsl does it for meshes.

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

struct PixelInput
{
    // Exactly the same as in Grass.hlsl, or the grass would not fit its own depth.
    precise float4 position : SV_Position;

    // The places in this picture and in the previous one, before the division by w.
    float4 place : PLACE;
    float4 previousPlace : PREVIOUS_PLACE;
};

struct PixelOutput
{
    float2 motion : SV_Target0;
};

PixelInput VertexMain(uint vertex : SV_VertexID, uint tile : SV_InstanceID)
{
    PixelInput output = (PixelInput)0; // All corners of a triangle in one point: nothing is drawn

    const Plant plant = GetPlant(vertex, tile);
    if (!plant.isThere)
        return output;

    const float2 lean = plant.lean + CalculateSway(plant, Ground.largeGusts, Ground.smallGusts, Ground.time);
    const float2 previousLean =
        plant.lean + CalculateSway(plant, Ground.previousLargeGusts, Ground.previousSmallGusts, Ground.previousTime);

    output.position = mul(Camera.viewProjection, float4(GetPlantVertex(plant, lean).place, 1.0));
    // The jitter is no movement.
    output.place = output.position - float4(Camera.jitter * output.position.w, 0.0, 0.0);
    output.previousPlace = mul(Ground.previousViewProjection, float4(GetPlantVertex(plant, previousLean).place, 1.0));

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
