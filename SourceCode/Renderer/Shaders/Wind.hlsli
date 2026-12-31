// The gusts that run over the level, for everything that the wind moves. So grass, bushes and trees bend together.

static const float2 WindDirection = float2(0.92, 0.39);

// How many meters the texture of the gusts covers. The same numbers are in Wind.cpp.
static const float LargeGustLength = 110.0;
static const float SmallGustLength = 43.0;

float ReadGusts(Texture2D<float4> spotTexture, SamplerState spotSampler, float2 place, float2 largeGusts, float2 smallGusts,
                float mipLevel)
{
    const float large = spotTexture.SampleLevel(spotSampler, place / LargeGustLength - largeGusts, mipLevel).b;
    const float small = spotTexture.SampleLevel(spotSampler, place / SmallGustLength - smallGusts, mipLevel).b;

    return large * 0.65 + small * 0.35;
}

// How strong the wind is at a place of the ground, from 0 to 1. The patterns come from the spots of the ground, the places of
// the gusts from Wind.h. The sampler must repeat the texture.
float CalculateGust(Texture2D<float4> spotTexture, SamplerState spotSampler, float2 place, float2 largeGusts,
                    float2 smallGusts)
{
    return smoothstep(0.25, 0.8, ReadGusts(spotTexture, spotSampler, place, largeGusts, smallGusts, 0.0));
}

// The same for heavy things. The texture has fine spots that shake light grass several times in a second. A tree is slower, so
// it feels only the large spots: a small mip level has nothing else.
float CalculateSlowGust(Texture2D<float4> spotTexture, SamplerState spotSampler, float2 place, float2 largeGusts,
                        float2 smallGusts)
{
    static const float MipLevel = 4.6;

    return smoothstep(0.36, 0.66, ReadGusts(spotTexture, spotSampler, place, largeGusts, smallGusts, MipLevel));
}
