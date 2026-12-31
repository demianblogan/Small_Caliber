// Spreads the light of fire around it, first along one axis and then along the other one.

// The same struct is in ShaderConstants.h.
struct BloomBlurConstants
{
    // To the next pixel along the axis of this pass, in pixels.
    int2 direction;

    // A place in the descriptor heap. The texture is as large as the target of this pass.
    uint lightTexture;
};

ConstantBuffer<BloomBlurConstants> Constants : register(b0);

struct PixelInput
{
    float4 position : SV_Position;
};

struct PixelOutput
{
    float4 color : SV_Target0;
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
    // The width of the bell curve, in pixels.
    static const float Width = 4.5;
    static const int Reach = 11;

    // No light comes from outside of the picture: there Load() gives 0.
    const Texture2D<float4> lightTexture = ResourceDescriptorHeap[Constants.lightTexture];
    const int2 pixel = int2(input.position.xy);
    float3 light = 0.0;
    float weightSum = 0.0;
    for (int step = -Reach; step <= Reach; ++step)
    {
        const float weight = exp(-0.5 * step * step / (Width * Width));
        light += lightTexture.Load(int3(pixel + Constants.direction * step, 0)).rgb * weight;
        weightSum += weight;
    }

    PixelOutput output;
    output.color = float4(light / weightSum, 1.0);

    return output;
}
