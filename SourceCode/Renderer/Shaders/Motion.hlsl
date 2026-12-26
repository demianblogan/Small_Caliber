// Draws the depth of the scene and how far every pixel has moved since the last frame.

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
ConstantBuffer<CameraConstants> Camera : register(b1);
StructuredBuffer<InstanceData> Instances : register(t0);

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
    precise const float4 worldPosition = mul(instance.world, float4(input.position, 1.0));

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    // The jitter is no movement.
    output.place = output.position - float4(Camera.jitter * output.position.w, 0.0, 0.0);
    output.previousPlace = mul(instance.previousPicture, float4(input.position, 1.0));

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
