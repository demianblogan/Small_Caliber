// Smooths the result of AmbientOcclusion.hlsl: takes the average of the sixteen pixels that looked in different directions.

// The same struct is in ShaderConstants.h.
struct AmbientOcclusionBlurConstants
{
    // A place in the descriptor heap. The texture is as large as the target of this pass.
    uint occlusionTexture;
};

ConstantBuffer<AmbientOcclusionBlurConstants> Constants : register(b0);

struct PixelInput
{
    float4 position : SV_Position;
};

struct PixelOutput
{
    float2 visibilityAndDistance : SV_Target0;
};

// One triangle that is larger than the picture and covers all of it, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};

    PixelInput output;
    output.position = float4(Corners[corner], 0.0, 1.0);

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float2> occlusionTexture = ResourceDescriptorHeap[Constants.occlusionTexture];
    int2 size;
    occlusionTexture.GetDimensions(size.x, size.y);

    const int2 pixel = int2(input.position.xy);
    const float distance = occlusionTexture.Load(int3(pixel, 0)).y;
    float visibility = 0.0;
    float weightSum = 0.0;
    [unroll] for (int y = -1; y <= 2; ++y)[unroll] for (int x = -1; x <= 2; ++x)
    {
        const float2 neighbor = occlusionTexture.Load(int3(clamp(pixel + int2(x, y), 0, size - 1), 0));

        // What lies a quarter of a meter nearer or farther is another thing: its shade must not spread to this one.
        const float weight = max(1.0 - abs(neighbor.y - distance) * 4.0, 0.001);
        visibility += neighbor.x * weight;
        weightSum += weight;
    }

    PixelOutput output;
    output.visibilityAndDistance = float2(visibility / weightSum, distance);

    return output;
}
