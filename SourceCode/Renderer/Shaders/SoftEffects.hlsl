// Lays fire and smoke over the scene. They were drawn into a smaller picture, because they are soft and cost much.

// The same struct is in ShaderConstants.h.
struct SoftEffectsConstants
{
    // From pixels of the small picture to pixels of the scene.
    float2 depthScale;

    // Places in the descriptor heap.
    uint effectTexture;
    uint depthTexture;
};

ConstantBuffer<SoftEffectsConstants> Constants : register(b0);

struct PixelInput
{
    float4 position : SV_Position;
};

// One triangle that is larger than the picture and covers all of it, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};

    PixelInput output;
    output.position = float4(Corners[corner], 0.0, 1.0);

    return output;
}

// The color is added to the picture. The alpha says how much of what is behind it disappears.
float4 PixelMain(PixelInput input)
    : SV_Target0
{
    const Texture2D<float4> effectTexture = ResourceDescriptorHeap[Constants.effectTexture];
    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];

    int2 size;
    effectTexture.GetDimensions(size.x, size.y);
    const float2 place = input.position.xy / Constants.depthScale - 0.5;
    const int2 corner = int2(floor(place));
    const float2 share = place - floor(place);

    int2 pixels[4];
    float4 colors[4];
    float4 sum = 0.0;
    for (int index = 0; index < 4; ++index)
    {
        pixels[index] = clamp(corner + int2(index & 1, index >> 1), 0, size - 1);
        colors[index] = effectTexture.Load(int3(pixels[index], 0));
        sum += colors[index];
    }

    // In most of the picture nothing burns.
    if (!any(sum))
        discard;

    // A small pixel knows only what is hidden at one point. At the edge of a tank the neighbors beyond the edge do not count,
    // or the smoke behind the tank would flow over it.
    static const float SameSurface = 0.01; // Differences of the distance, as a share of it
    static const float OtherSurface = 0.04;
    static const float SmallestWeight = 0.0001; // If all neighbors are beyond the edge

    const float depth = depthTexture.Load(int3(input.position.xy, 0));
    float4 color = 0.0;
    float weightSum = 0.0;
    for (int neighbor = 0; neighbor < 4; ++neighbor)
    {
        // The same point as in EffectDepth.hlsli.
        const float neighborDepth = depthTexture.Load(int3((pixels[neighbor] + 0.5) * Constants.depthScale, 0));
        const float difference = abs(neighborDepth - depth) / max(max(neighborDepth, depth), 1e-6);
        const float2 shares = lerp(1.0 - share, share, float2(neighbor & 1, neighbor >> 1));
        const float weight =
            shares.x * shares.y * max(1.0 - smoothstep(SameSurface, OtherSurface, difference), SmallestWeight);
        color += colors[neighbor] * weight;
        weightSum += weight;
    }

    return color / max(weightSum, 1e-9);
}
