// The first triangle: it shows that shaders are compiled, loaded and run.
// TODO(Renderer): replaced by the shader of a mesh, which gets its vertices from a buffer.

struct PixelInput
{
    float4 position : SV_Position;
    float3 color : COLOR;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// In clip space: the middle of the screen is (0, 0), its upper right corner (1, 1). Counter-clockwise.
static const float2 Positions[3] = {float2(0.0, 0.6), float2(-0.5, -0.6), float2(0.5, -0.6)};

// In linear numbers, as all colors in shaders.
static const float3 Colors[3] = {float3(1.0, 0.05, 0.02), float3(0.02, 0.8, 0.05), float3(1.0, 0.6, 0.0)};

PixelInput VertexMain(uint vertexIndex : SV_VertexID)
{
    PixelInput output;
    output.position = float4(Positions[vertexIndex], 0.0, 1.0);
    output.color = Colors[vertexIndex];

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    PixelOutput output;
    output.color = float4(input.color, 1.0);

    return output;
}
