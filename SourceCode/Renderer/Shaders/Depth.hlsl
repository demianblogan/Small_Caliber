// Draws only the depth of the scene, as the camera or the sun sees it, so there is no pixel shader.

// The same structs are in ShaderConstants.h.
struct InstanceData
{
    // Takes a point of the mesh to its place in the world.
    float4x4 world;

    // The color of the player.
    float3 paintColor;
    float unused;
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

struct CameraConstants
{
    // Takes a point of the world to its place in the picture.
    float4x4 viewProjection;
    float3 position;
};

ConstantBuffer<BatchConstants> Batch : register(b0);
ConstantBuffer<CameraConstants> Camera : register(b1);
StructuredBuffer<InstanceData> Instances : register(t0);

struct VertexInput
{
    float3 position : POSITION;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct VertexOutput
{
    // Exactly the same as in Mesh.hlsl, or the scene would not fit its own depth.
    precise float4 position : SV_Position;
};

VertexOutput VertexMain(VertexInput input)
{
    const float4x4 world = Instances[Batch.firstInstance + input.copy].world;
    precise const float4 worldPosition = mul(world, float4(input.position, 1.0));

    VertexOutput output;
    output.position = mul(Camera.viewProjection, worldPosition);

    return output;
}
