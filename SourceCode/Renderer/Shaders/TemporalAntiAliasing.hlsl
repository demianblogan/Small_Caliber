// Smooths the picture with the help of the previous ones (TAA). The camera looks at another place inside of the pixels in
// every frame, and the pictures are put together: about ten of them are in the result.
//
// The previous result is read where the pixel was then. What is seen there may have been hidden, or the light may have
// changed. So the old color must fit the colors around the pixel in the new picture, or it is moved to them: otherwise
// things would leave trails behind.
//
// Colors are min16float: a card may calculate them with 16 bits instead of 32, as exactly as the textures hold them. Sums and
// the mixing itself stay in 32 bits.

// The same struct is in ShaderConstants.h.
struct TemporalAntiAliasingConstants
{
    static const uint NoHistory = 0xFFFFFFFF;

    // Places in the descriptor heap. All textures are as large as the picture.
    uint sceneTexture;
    uint motionTexture;
    uint depthTexture;
    uint historyTexture;
};

ConstantBuffer<TemporalAntiAliasingConstants> Constants : register(b0);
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

// Bright light is pressed below 1 for the mixing. Without that, one bright pixel would outweigh all others, and its edge
// would stay rough.
min16float3 Compress(min16float3 light)
{
    return light / (1.0 + max(light.r, max(light.g, light.b)));
}

float3 Expand(float3 color)
{
    return color / max(1.0 - max(color.r, max(color.g, color.b)), 0.001);
}

// Brightness and two differences of colors. The colors around a pixel fill a smaller box in these numbers.
min16float3 ConvertToYCoCg(min16float3 color)
{
    return min16float3(dot(color, min16float3(0.25, 0.5, 0.25)), dot(color, min16float3(0.5, 0.0, -0.5)),
                       dot(color, min16float3(-0.25, 0.5, -0.25)));
}

float3 ConvertFromYCoCg(float3 color)
{
    const float rest = color.x - color.z;

    return float3(rest + color.y, color.x + color.z, rest - color.y);
}

// At the edge of a thing, the motion of what is in front counts: its smooth edge moves with it. Depth is reversed.
float2 FindMotion(int2 texel, int2 size)
{
    static const int2 Corners[] = {int2(-1, -1), int2(1, -1), int2(-1, 1), int2(1, 1)};

    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];
    const Texture2D<float2> motionTexture = ResourceDescriptorHeap[Constants.motionTexture];

    int2 nearest = texel;
    float nearestDepth = depthTexture.Load(int3(texel, 0));
    [unroll] for (int index = 0; index < 4; ++index)
    {
        const int2 neighbor = clamp(texel + Corners[index], 0, size - 1);
        const float depth = depthTexture.Load(int3(neighbor, 0));
        if (depth > nearestDepth)
        {
            nearest = neighbor;
            nearestDepth = depth;
        }
    }

    return motionTexture.Load(int3(nearest, 0));
}

// Reads between the pixels with the curve of Catmull and Rom, which keeps the picture sharp: a plain average would blur it a
// little more in every frame of a movement. Sixteen pixels are needed; the sampler averages neighbors, so five reads are
// enough when the corners are left out.
float3 ReadHistory(float2 place, float2 size)
{
    const Texture2D<float4> historyTexture = ResourceDescriptorHeap[Constants.historyTexture];

    const float2 position = place * size;
    const float2 middle = floor(position - 0.5) + 0.5;
    const float2 f = position - middle;

    const float2 before = f * (-0.5 + f * (1.0 - 0.5 * f));
    const float2 first = 1.0 + f * f * (-2.5 + 1.5 * f);
    const float2 second = f * (0.5 + f * (2.0 - 1.5 * f));
    const float2 after = f * f * (-0.5 + 0.5 * f);
    const float2 inner = first + second;

    const float2 placeBefore = (middle - 1.0) / size;
    const float2 placeInner = (middle + second / inner) / size;
    const float2 placeAfter = (middle + 2.0) / size;

    float4 sum = 0.0;
    sum += float4(historyTexture.SampleLevel(PictureSampler, placeInner, 0.0).rgb, 1.0) * inner.x * inner.y;
    sum += float4(historyTexture.SampleLevel(PictureSampler, float2(placeBefore.x, placeInner.y), 0.0).rgb, 1.0) * before.x *
           inner.y;
    sum += float4(historyTexture.SampleLevel(PictureSampler, float2(placeAfter.x, placeInner.y), 0.0).rgb, 1.0) * after.x *
           inner.y;
    sum += float4(historyTexture.SampleLevel(PictureSampler, float2(placeInner.x, placeBefore.y), 0.0).rgb, 1.0) * inner.x *
           before.y;
    sum += float4(historyTexture.SampleLevel(PictureSampler, float2(placeInner.x, placeAfter.y), 0.0).rgb, 1.0) * inner.x *
           after.y;

    // The curve can go below zero next to a bright edge.
    return max(sum.rgb / sum.a, 0.0);
}

// Moves the color on the straight way to the middle of the box, until it is inside.
float3 ClipToBox(float3 color, float3 middle, float3 halfSize)
{
    const float3 way = color - middle;
    const float3 parts = abs(way) / max(halfSize, 0.0001);

    return middle + way / max(1.0, max(parts.x, max(parts.y, parts.z)));
}

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float4> sceneTexture = ResourceDescriptorHeap[Constants.sceneTexture];
    int2 size;
    sceneTexture.GetDimensions(size.x, size.y);
    const int2 texel = int2(input.position.xy);

    // Only the color of the pixel itself goes into the result: together with its neighbors the picture would be blurred. It is
    // read once more by itself, because picking it out in the loop takes an Intel card more than a millisecond longer.
    const float3 current = ConvertToYCoCg(Compress(min16float3(sceneTexture.Load(int3(texel, 0)).rgb)));

    // The nine colors around the pixel: their average and how much they differ.
    float3 sum = 0.0;
    float3 squareSum = 0.0;
    [unroll] for (int y = -1; y <= 1; ++y)
    {
        [unroll] for (int x = -1; x <= 1; ++x)
        {
            const int2 neighbor = clamp(texel + int2(x, y), 0, size - 1);
            const float3 color = ConvertToYCoCg(Compress(min16float3(sceneTexture.Load(int3(neighbor, 0)).rgb)));
            sum += color;
            squareSum += color * color;
        }
    }

    PixelOutput output;
    output.color = float4(Expand(ConvertFromYCoCg(current)), 1.0);
    if (Constants.historyTexture == TemporalAntiAliasingConstants::NoHistory)
        return output;

    const float2 motion = FindMotion(texel, size);
    const float2 previousPlace = input.position.xy / size + motion;
    if (any(previousPlace < 0.0) || any(previousPlace > 1.0))
        return output;

    static const float BoxSize = 1.25; // Larger: smoother edges, but trails
    const float3 average = sum / 9.0;
    const float3 deviation = sqrt(max(squareSum / 9.0 - average * average, 0.0));
    const float3 history = ConvertToYCoCg(Compress(min16float3(ReadHistory(previousPlace, size))));
    const float3 fittingHistory = ClipToBox(history, average, deviation * BoxSize);

    // What moves gets more of the new picture: the old one is read between its pixels and loses a little sharpness every time.
    static const float NewPartAtRest = 0.1;
    static const float NewPartInMotion = 0.2;
    const float newPart = lerp(NewPartAtRest, NewPartInMotion, saturate(length(motion * size)));
    output.color.rgb = Expand(max(ConvertFromYCoCg(lerp(fittingHistory, current, newPart)), 0.0));

    return output;
}
