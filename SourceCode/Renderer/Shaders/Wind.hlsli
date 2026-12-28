// The gusts that run over the level, for everything that the wind moves. So grass, bushes and trees bend together.

static const float2 WindDirection = float2(0.92, 0.39);

// How strong the wind is at a place of the ground, from 0 to 1. The patterns come from the spots of the ground, the places of
// the gusts from Wind.h. The sampler must repeat the texture.
float CalculateGust(Texture2D<float4> spotTexture, SamplerState spotSampler, float2 place, float2 largeGusts,
                    float2 smallGusts)
{
    // How many meters the texture covers. The same numbers are in Wind.cpp.
    static const float LargeGustLength = 110.0;
    static const float SmallGustLength = 43.0;

    const float large = spotTexture.SampleLevel(spotSampler, place / LargeGustLength - largeGusts, 0.0).b;
    const float small = spotTexture.SampleLevel(spotSampler, place / SmallGustLength - smallGusts, 0.0).b;

    return smoothstep(0.25, 0.8, large * 0.65 + small * 0.35);
}
