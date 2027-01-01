// The copies of the meshes and where the wind moves them, for all shaders that draw meshes. All of them must find exactly the
// same places, or the scene would not fit its own depth.

#include "GroundShape.hlsli"
#include "ShockWave.hlsli"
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

    // How far a strong gust moves the leaves, in meters. 0 for a trunk.
    float leafShift;

    // The same as windBend for a blast with the strength 1.
    float blastBend;

    // How much of the paint a fire has taken, from 0 to 1.
    float burn;

    // The marks of the whole object, see Damage.hlsli, and which node of the model this copy is.
    uint firstHitMark;
    uint hitMarkCount;
    uint node;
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

// How far the wind and the blasts move a point of the world at a moment. The last arguments come from Wind.h.
float3 CalculateWindShift(InstanceData instance, float3 place, SamplerState spotSampler, float2 largeGusts, float2 smallGusts,
                          float time)
{
    if (instance.windBend == 0.0 && instance.leafShift == 0.0)
        return 0.0;

    const float2 root = float2(instance.world[0][3], instance.world[2][3]);
    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    const float gust = CalculateSlowGust(spotTexture, spotSampler, root, largeGusts, smallGusts);

    // The whole plant bends like a rod that is fixed in the ground. Every plant has its own rhythm.
    const float phase = dot(root, float2(0.71, 0.43));
    const float height = max(place.y, 0.0);
    const float2 blast = CalculateBlast(place.xz, time);
    const float blastStrength = length(blast);
    const float2 limitedBlast = blast * (min(blastStrength, 1.0) / max(blastStrength, 0.001));
    const float2 bend =
        (WindDirection * ((gust + 0.13 * sin(time * 1.1 + phase)) * instance.windBend) + limitedBlast * instance.blastBend) *
        (height * height);

    // The parts of the crown swing slowly around it, neighbors almost together, so that nothing is torn apart.
    const float3 offset = place - float3(root.x, 0.0, root.y);
    const float3 swingPhases =
        float3(dot(offset, float3(0.9, 0.7, 0.5)) + phase, dot(offset, float3(-0.8, 0.4, 1.0)) + phase * 1.7,
               dot(offset, float3(0.4, 0.9, -0.9)) + phase * 0.6);
    const float swingStrength = 0.24 + gust;
    float3 swing = sin(time * float3(0.95, 1.25, 0.8) + swingPhases) * float3(1.0, 0.6, 1.0) * swingStrength;
    swing.xz += WindDirection * (0.9 * gust * swingStrength);

    static const float BlastStrength = 0.9;
    swing.xz += blast * BlastStrength;

    // The leaves tremble.
    const float3 tremblePhases = offset.zxy * 5.0 + offset.yzx * 3.1 + phase;
    const float3 trembling = sin(time * float3(4.1, 4.9, 4.5) + tremblePhases) * (0.07 + 0.21 * gust);

    return (float3(bend, 0.0).xzy + (swing + trembling) * instance.leafShift) * instance.windShare;
}

float4 CalculateMeshPlace(InstanceData instance, float3 position, SamplerState spotSampler)
{
    const float4 place = mul(instance.world, float4(position, 1.0));

    return place +
           float4(CalculateWindShift(instance, place.xyz, spotSampler, Ground.largeGusts, Ground.smallGusts, Ground.time),
                  0.0);
}
