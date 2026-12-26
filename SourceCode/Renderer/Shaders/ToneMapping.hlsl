// Turns the light of the scene, which has no upper limit, into the colors of the screen.

// The same struct is in ShaderConstants.h.
struct ToneMappingConstants
{
    // A place in the descriptor heap. The texture is as large as the picture.
    uint sceneTexture;
};

ConstantBuffer<ToneMappingConstants> Constants : register(b0);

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

// Bright light fades softly into white instead of being cut off (the ACES curve, fitted by Krzysztof Narkowicz).
float3 CompressBrightness(float3 light)
{
    return saturate(light * (2.51 * light + 0.03) / (light * (2.43 * light + 0.59) + 0.14));
}

// Monitors expect sRGB, where the numbers grow like the eye sees brightness.
float3 ConvertToSRGB(float3 color)
{
    const float3 dark = color * 12.92;
    const float3 bright = 1.055 * pow(color, 1.0 / 2.4) - 0.055;

    return select(color <= 0.0031308, dark, bright);
}

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float4> sceneTexture = ResourceDescriptorHeap[Constants.sceneTexture];
    const float3 light = sceneTexture.Load(int3(input.position.xy, 0)).rgb;

    PixelOutput output;
    output.color = float4(ConvertToSRGB(CompressBrightness(light)), 1.0);

    return output;
}
