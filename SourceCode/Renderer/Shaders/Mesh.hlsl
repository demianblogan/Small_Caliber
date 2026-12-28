#include "Lighting.hlsli"

// The same structs are in ShaderConstants.h.
struct InstanceData
{
    // Takes a point of the mesh to its place in the world.
    float4x4 world;

    // The color of the player.
    float3 paintColor;
    float unused;

    // Takes a point of the mesh to its place in the previous picture.
    float4x4 previousPicture;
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

struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 texCoord : TEXCOORD;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct PixelInput
{
    // Exactly the same as in Motion.hlsl, or the scene would not fit its own depth.
    precise float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
    float3 worldNormal : NORMAL;
    float4 worldTangent : TANGENT;
    float2 texCoord : TEXCOORD;
    nointerpolation float3 paintColor : PAINT_COLOR;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(VertexInput input)
{
    const InstanceData instance = Instances[Batch.firstInstance + input.copy];
    precise const float4 worldPosition = mul(instance.world, float4(input.position, 1.0));

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    output.worldPosition = worldPosition.xyz;
    // TODO(Renderer): a mesh that is stretched and turned at once needs its own matrix for normals.
    output.worldNormal = mul((float3x3)instance.world, input.normal);
    output.worldTangent = float4(mul((float3x3)instance.world, input.tangent.xyz), input.tangent.w);
    output.texCoord = input.texCoord;
    output.paintColor = instance.paintColor;

    return output;
}

// The normal texture tells how small dents turn the surface. Its red axis goes along the tangent and green along the
// bitangent. The third axis, straight out, is not in a compressed texture: it follows from the length, which is always 1.
float3 CalculateNormal(PixelInput input)
{
    const Texture2D<float4> normalTexture = ResourceDescriptorHeap[Batch.normalTexture];
    const float2 slope = normalTexture.SampleBias(SurfaceSampler, input.texCoord, Camera.textureBias).xy * 2.0 - 1.0;
    const float3 detail = float3(slope, sqrt(saturate(1.0 - dot(slope, slope))));

    const float3 normal = normalize(input.worldNormal);
    // Between the corners of a triangle the tangent is not exactly at a right angle to the normal.
    const float3 tangent = normalize(input.worldTangent.xyz - normal * dot(normal, input.worldTangent.xyz));
    const float3 bitangent = cross(normal, tangent) * input.worldTangent.w;

    return normalize(tangent * detail.x + bitangent * detail.y + normal * detail.z);
}

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float4> colorTexture = ResourceDescriptorHeap[Batch.colorTexture];
    const Texture2D<float4> surfaceTexture = ResourceDescriptorHeap[Batch.surfaceTexture];

    // The color texture holds everything that is not paint, its alpha is the amount of paint.
    const float4 color = colorTexture.SampleBias(SurfaceSampler, input.texCoord, Camera.textureBias);
    const float3 properties = surfaceTexture.SampleBias(SurfaceSampler, input.texCoord, Camera.textureBias).rgb;

    Surface surface;
    surface.position = input.worldPosition;
    surface.color = color.rgb + color.a * input.paintColor;
    surface.normal = CalculateNormal(input);
    surface.shapeNormal = normalize(input.worldNormal);
    surface.roughness = properties.g;
    surface.metalness = properties.b;
    surface.skyVisibility = properties.r;
    surface.sunVisibility = 1.0;

    PixelOutput output;
    output.color = float4(CalculateLight(surface, input.position), 1.0);

    return output;
}
