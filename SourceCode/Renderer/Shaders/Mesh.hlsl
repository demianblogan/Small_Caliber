// The same structs are in ShaderConstants.h.
struct ObjectConstants
{
    // Takes a point of the mesh to its place in the world.
    float4x4 world;
    float4 color;
};

struct CameraConstants
{
    // Takes a point of the world to its place in the picture.
    float4x4 viewProjection;
};

ConstantBuffer<ObjectConstants> Object : register(b0);
ConstantBuffer<CameraConstants> Camera : register(b1);

struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
};

struct PixelInput
{
    float4 position : SV_Position;
    float3 worldNormal : NORMAL;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(VertexInput input)
{
    const float4 worldPosition = mul(Object.world, float4(input.position, 1.0));

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    // TODO(Renderer): a mesh that is stretched and turned at once needs its own matrix for normals.
    output.worldNormal = mul((float3x3)Object.world, input.normal);

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    // TODO(Renderer): real light. This is only enough to tell the sides of a box apart.
    const float3 directionToLight = normalize(float3(0.4, 1.0, 0.7));
    const float brightness = 0.25 + 0.75 * saturate(dot(normalize(input.worldNormal), directionToLight));

    PixelOutput output;
    output.color = float4(Object.color.rgb * brightness, 1.0);

    return output;
}
