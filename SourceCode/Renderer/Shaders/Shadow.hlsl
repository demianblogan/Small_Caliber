// Draws the scene as the sun sees it. Only the depth is kept, so there is no pixel shader.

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

ConstantBuffer<BatchConstants> Batch : register(b0);
ConstantBuffer<CameraConstants> Sun : register(b1);
StructuredBuffer<InstanceData> Instances : register(t0);

struct VertexInput
{
    float3 position : POSITION;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct VertexOutput
{
    float4 position : SV_Position;
};

VertexOutput VertexMain(VertexInput input)
{
    const float4x4 world = Instances[Batch.firstInstance + input.copy].world;
    const float4 worldPosition = mul(world, float4(input.position, 1.0));

    VertexOutput output;
    output.position = mul(Sun.viewProjection, worldPosition);

    return output;
}
