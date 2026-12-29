// The copies of the meshes and where the wind moves them, for all shaders that draw meshes. All of them must find exactly the
// same places, or the scene would not fit its own depth.

#include "GroundShape.hlsli"
#include "Wind.hlsli"

// The same structs are in ShaderConstants.h.
struct InstanceData
{
    // Takes a point of the mesh to its place in the world.
    float4x4 world;

    // The color of the player.
    float3 paintColor;

    // How far the wind moves a point one meter above the ground, in meters. It grows with the square of the height.
    float windBend;

    // Takes a point of the mesh to its place in the previous picture.
    float4x4 previousPicture;

    // 1 hides everything behind the mesh.
    float opacity;

    // How much of the wind the thing feels, from 0 to 1.
    float windShare;
    float2 unused;
};

struct BatchConstants
{
    // Places in the descriptor heap.
    uint colorTexture;
    uint surfaceTexture;
    uint normalTexture;

    // Where the copies start in the buffer of instances.
    uint firstInstance;
};

ConstantBuffer<BatchConstants> Batch : register(b0);
StructuredBuffer<InstanceData> Instances : register(t0);

// How far the wind moves a point of the world at a moment. The last arguments come from Wind.h.
float3 CalculateWindShift(InstanceData instance, float3 place, SamplerState spotSampler, float2 largeGusts, float2 smallGusts,
                          float time)
{
    if (instance.windBend == 0.0)
        return 0.0;

    const float2 root = float2(instance.world[0][3], instance.world[2][3]);
    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    const float gust = CalculateGust(spotTexture, spotSampler, root, largeGusts, smallGusts);

    // The whole plant bends like a rod that is fixed in the ground, and swings around that. Every plant has its own rhythm.
    const float phase = dot(root, float2(0.71, 0.43));
    const float swing = sin(time * 1.7 + phase) * (0.22 + 0.30 * gust);
    const float height = max(place.y, 0.0);
    const float2 bend = WindDirection * ((0.10 + 0.55 * gust + swing) * instance.windBend * height * height);

    // The branches move a little by themselves, the more, the farther they are from the trunk.
    const float branch = saturate(length(place.xz - root) * 0.4) * (0.04 + 0.08 * gust);
    const float2 trembling = sin(time * float2(2.6, 3.3) + dot(place, float3(1.1, 1.4, 0.9)) + phase + float2(0.0, 1.7));

    return float3((bend + trembling * branch) * instance.windShare, 0.0).xzy;
}

float4 CalculateMeshPlace(InstanceData instance, float3 position, SamplerState spotSampler)
{
    const float4 place = mul(instance.world, float4(position, 1.0));

    return place +
           float4(CalculateWindShift(instance, place.xyz, spotSampler, Ground.largeGusts, Ground.smallGusts, Ground.time),
                  0.0);
}
