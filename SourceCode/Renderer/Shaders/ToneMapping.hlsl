// Turns the light of the scene, which has no upper limit, into the colors of the screen. On the way it sharpens small details
// and darkens the corners. When the player is hit, the edges become dark and the colors drift apart for a moment.
//
// Colors are min16float: a card may calculate them with 16 bits instead of 32. That is as exact as the texture they come from,
// and it saves an Intel card a quarter of the time.

// The same struct is in ShaderConstants.h.
struct ToneMappingConstants
{
    // A place in the descriptor heap. The texture is as large as the picture.
    uint sceneTexture;

    // The number of a ToneCurve.
    uint curve;

    // From 0 to 1.
    float sharpness;
    float vignette;

    // A place in the descriptor heap, or NoBloom.
    uint bloomTexture;

    // Only for a moment after a hit: from 0 to 1, and how far the colors drift apart in the corners, as a part of the size of
    // the picture. Two numbers of 16 bits.
    uint shock;

    static const uint NoBloom = 0xFFFFFFFF;
};

ConstantBuffer<ToneMappingConstants> Constants : register(b0);
SamplerState PictureSampler : register(s2);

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

// All curves let bright light fade softly into white instead of cutting it off.

// The curve of films, fitted by Krzysztof Narkowicz.
min16float3 ApplyACES(min16float3 light)
{
    // Everything above it is white anyway, and the square would be too large for 16 bits.
    static const min16float Brightest = 100.0;
    light = min(light, Brightest);

    return saturate(light * (2.51 * light + 0.03) / (light * (2.43 * light + 0.59) + 0.14));
}

// "PBR Neutral" of Khronos. It changes only what is brighter than the start of the compression, so a surface keeps the
// color that was painted.
float3 ApplyNeutral(float3 light)
{
    // Every surface reflects 4 % of the light without its color. That makes colors paler, so it is taken away.
    static const float Reflectance = 0.04;
    static const float CompressionStart = 0.8 - Reflectance;
    static const float Desaturation = 0.15;

    const float darkest = min(light.r, min(light.g, light.b));
    const float offset = darkest < 2.0 * Reflectance ? darkest - darkest * darkest / (4.0 * Reflectance) : Reflectance;
    const float3 color = light - offset;

    const float peak = max(color.r, max(color.g, color.b));
    if (peak < CompressionStart)
        return color;

    // The brightest channel comes closer and closer to 1, the others keep their relation to it.
    static const float Range = 1.0 - CompressionStart;
    const float newPeak = 1.0 - Range * Range / (peak + Range - CompressionStart);
    const float whiteness = 1.0 - 1.0 / (Desaturation * (peak - newPeak) + 1.0);

    return lerp(color * newPeak / peak, newPeak, whiteness);
}

// AgX of Troy Sobotka, fitted by Benjamin Wrensch. The colors are mixed a little before the curve and separated after it,
// so a bright color becomes pale and does not change into another one.
float3 ApplyAgX(float3 light)
{
    static const float3x3 Mixing = {0.842479062, 0.0423282423, 0.0423756549, 0.0784336,  0.878468636,
                                    0.0784336,   0.0792237451, 0.0791661275, 0.879142974};
    static const float3x3 Separation = {1.196879005,   -0.0528968518, -0.0529716355, -0.0980208811, 1.15190313,
                                        -0.0980434501, -0.0990297441, -0.0989611768, 1.151073673};

    // The range of brightness, as powers of two.
    static const float Darkest = -12.47393;
    static const float Brightest = 4.026069;

    const float3 mixedLight = max(mul(light, Mixing), 1e-10);
    const float3 x = saturate((log2(mixedLight) - Darkest) / (Brightest - Darkest));

    // A polynomial instead of the original table.
    const float3 x2 = x * x;
    const float3 x4 = x2 * x2;
    const float3 curve = 15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232;

    // The curve gives colors for the screen, but here linear numbers are needed.
    return pow(saturate(mul(curve, Separation)), 2.2);
}

// The numbers are the ones of ToneCurve in PostEffectSettings.h.
min16float3 CompressBrightness(min16float3 light)
{
    switch (Constants.curve)
    {
        case 1:
            return min16float3(ApplyNeutral(light));
        case 2:
            return min16float3(ApplyAgX(light));
        default:
            return ApplyACES(light);
    }
}

// Monitors expect sRGB, where the numbers grow like the eye sees brightness.
float3 ConvertToSRGB(float3 color)
{
    const float3 dark = color * 12.92;
    const float3 bright = 1.055 * pow(color, 1.0 / 2.4) - 0.055;

    return select(color <= 0.0031308, dark, bright);
}

// The light that fire spreads around it. It is so soft that the neighbors of a pixel have the same.
min16float3 ReadBloom(float2 place)
{
    // With 0.40 the middle of an explosion was only a bright spot.
    static const float BloomStrength = 0.15;

    if (Constants.bloomTexture == ToneMappingConstants::NoBloom)
        return 0.0;

    const Texture2D<float4> bloomTexture = ResourceDescriptorHeap[Constants.bloomTexture];

    return min16float3(bloomTexture.SampleLevel(PictureSampler, place, 0.0).rgb * BloomStrength);
}

min16float3 ReadColor(int2 texel, int2 size, min16float3 bloom)
{
    const Texture2D<float4> sceneTexture = ResourceDescriptorHeap[Constants.sceneTexture];

    return CompressBrightness(min16float3(sceneTexture.Load(int3(clamp(texel, 0, size - 1), 0)).rgb) + bloom);
}

// Makes the pixel differ more from its four neighbors. This is the idea of AMD's CAS: where the neighbors differ much already
// or come close to black or white, less is done, so no bright lines appear along edges.
min16float3 Sharpen(min16float3 color, int2 texel, int2 size, min16float3 bloom)
{
    static const min16float MaxWeight = 0.2; // At 0.25 the sum of the weights would be 0

    const min16float3 up = ReadColor(texel - int2(0, 1), size, bloom);
    const min16float3 left = ReadColor(texel - int2(1, 0), size, bloom);
    const min16float3 right = ReadColor(texel + int2(1, 0), size, bloom);
    const min16float3 down = ReadColor(texel + int2(0, 1), size, bloom);

    const min16float3 darkest = min(color, min(min(up, down), min(left, right)));
    const min16float3 brightest = max(color, max(max(up, down), max(left, right)));
    const min16float3 room = sqrt(saturate(min(darkest, 1.0 - brightest) / max(brightest, min16float(0.001))));
    const min16float3 weight = -MaxWeight * min16float(Constants.sharpness) * room;

    return saturate((color + (up + left + right + down) * weight) / (1.0 + 4.0 * weight));
}

// The part of the light that is left: 1 in the middle, the least in the corners.
float CalculateVignette(float2 place)
{
    const float2 way = place * 2.0 - 1.0;
    const float distance = dot(way, way) * 0.5; // 1 in the corners

    // After a hit the darkness comes closer to the middle, but never covers it.
    static const float ShockStrength = 0.8;
    const float shock = f16tof32(Constants.shock) * ShockStrength * smoothstep(0.08, 0.95, distance);

    return (1.0 - Constants.vignette * distance * distance) * (1.0 - shock);
}

// Like in a lens that is shaken: red is a little larger than green and blue a little smaller. Only the difference to the
// color without the shift is added, so the sharpening stays.
float3 CalculateAberration(float2 place, float strength, float3 color, float3 bloom)
{
    const Texture2D<float4> sceneTexture = ResourceDescriptorHeap[Constants.sceneTexture];
    const float2 shift = (place * 2.0 - 1.0) * strength;
    const float3 redLight = sceneTexture.SampleLevel(PictureSampler, place - shift, 0.0).rgb;
    const float3 blueLight = sceneTexture.SampleLevel(PictureSampler, place + shift, 0.0).rgb;

    return float3(CompressBrightness(min16float3(redLight + bloom)).r - color.r, 0.0,
                  CompressBrightness(min16float3(blueLight + bloom)).b - color.b);
}

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float4> sceneTexture = ResourceDescriptorHeap[Constants.sceneTexture];
    int2 size;
    sceneTexture.GetDimensions(size.x, size.y);
    const int2 texel = int2(input.position.xy);

    const min16float3 bloom = ReadBloom(input.position.xy / size);
    const min16float3 plainColor = ReadColor(texel, size, bloom);
    min16float3 toneColor = plainColor;
    if (Constants.sharpness > 0.0)
        toneColor = Sharpen(toneColor, texel, size, bloom);
    const float aberration = f16tof32(Constants.shock >> 16);
    [branch] if (aberration > 0.0) toneColor =
        min16float3(saturate(toneColor + CalculateAberration(input.position.xy / size, aberration, plainColor, bloom)));
    const float3 color = toneColor * CalculateVignette(input.position.xy / size);

    PixelOutput output;
    output.color = float4(ConvertToSRGB(color), 1.0);

    return output;
}
