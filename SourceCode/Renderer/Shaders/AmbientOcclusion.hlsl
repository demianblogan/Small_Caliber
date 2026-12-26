// Finds for every point how much of the sky it sees: corners and places under things see little of it. Everything comes from
// the depth of the picture, so only what the camera sees can cover the sky.
//
// This is GTAO ("Practical Real-Time Strategies for Accurate Indirect Occlusion", Jimenez and others, 2016). The world
// around a point is cut along a few planes that go through the camera. In every plane we look for the highest things on both
// sides, and the angle between them is the visible sky.

static const float Pi = 3.14159265;

// The same struct is in ShaderConstants.h.
struct AmbientOcclusionConstants
{
    // A place in the descriptor heap. The texture is twice as large as the target of this pass.
    uint depthTexture;

    // Things farther away than that do not count. In meters.
    float radius;

    // How far the picture reaches from its middle to the right and up, at a distance of one meter.
    float2 reach;

    // The distance to a surface is x / (depth + y), see CalculateDepthFactors().
    float2 depthFactors;

    // In how many planes the shader looks for things, and by which part of a full turn they are turned.
    uint sliceCount;
    float sampleTurn;
};

ConstantBuffer<AmbientOcclusionConstants> Constants : register(b0);

struct PixelInput
{
    float4 position : SV_Position;
};

struct PixelOutput
{
    // The visible part of the sky, and the distance from the camera in meters for the smoothing.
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

// The point that is seen in a pixel of the depth texture. X goes to the right, Y up and Z to the camera, which is at 0.
float3 FindPoint(int2 texel, int2 size)
{
    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];
    texel = clamp(texel, 0, size - 1);
    const float distance = Constants.depthFactors.x / (depthTexture.Load(int3(texel, 0)) + Constants.depthFactors.y);
    const float2 place = ((texel + 0.5) / size * 2.0 - 1.0) * float2(1.0, -1.0);

    return float3(place * Constants.reach * distance, -distance);
}

// Of the two steps to the neighbors, the one that stays on the same surface.
float3 ChooseStep(float3 first, float3 second)
{
    return abs(first.z) < abs(second.z) ? first : second;
}

float3 FindNormal(float3 surfacePoint, int2 texel, int2 size)
{
    const float3 right =
        ChooseStep(FindPoint(texel + int2(1, 0), size) - surfacePoint, surfacePoint - FindPoint(texel - int2(1, 0), size));
    const float3 up =
        ChooseStep(FindPoint(texel - int2(0, 1), size) - surfacePoint, surfacePoint - FindPoint(texel + int2(0, 1), size));

    return normalize(cross(right, up));
}

// The cosine of the angle between the direction to the camera and the highest thing so far. What is far away fades out.
float RaiseHorizon(float horizon, float lowest, float3 toThing, float3 toCamera)
{
    const float distance = max(length(toThing), 0.0001);
    const float influence = saturate(2.0 - 2.0 * distance / Constants.radius);

    return max(horizon, lerp(lowest, dot(toThing / distance, toCamera), influence));
}

// The light from the visible part of a half plane: from the direction of the camera to the angle of the horizon.
float CalculateArc(float horizonAngle, float normalAngle)
{
    return 0.25 * (cos(normalAngle) + 2.0 * horizonAngle * sin(normalAngle) - cos(2.0 * horizonAngle - normalAngle));
}

PixelOutput PixelMain(PixelInput input)
{
    static const int StepCount = 4; // On each side

    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];
    int2 size;
    depthTexture.GetDimensions(size.x, size.y);

    const int2 pixel = int2(input.position.xy);
    const int2 texel = min(pixel * 2, size - 1);
    float3 surfacePoint = FindPoint(texel, size);
    const float distance = -surfacePoint.z;
    const float3 normal = FindNormal(surfacePoint, texel, size);
    const float3 toCamera = normalize(-surfacePoint);

    // Otherwise a flat surface would cover itself here and there.
    surfacePoint += normal * 0.02;

    // Sixteen pixels in a square look in different directions, and the smoothing puts their results together. With the TAA the
    // directions also change in every frame.
    const float turn = frac((((pixel.x + pixel.y) & 3) * 4 + (pixel.x & 3)) / 16.0 + Constants.sampleTurn);
    const float shift = frac(((pixel.y - pixel.x) & 3) / 4.0 + Constants.sampleTurn);

    const float radiusInTexels = Constants.radius / (distance * Constants.reach.y) * 0.5 * size.y;
    float visibility = 0.0;
    [loop] for (uint slice = 0; slice < Constants.sliceCount; ++slice)
    {
        const float angle = (slice + turn) * Pi / Constants.sliceCount;
        const float3 direction = float3(cos(angle), sin(angle), 0.0);

        // The normal as it is seen in the plane, and its angle to the direction of the camera.
        const float3 across = direction - toCamera * dot(direction, toCamera);
        const float3 axis = normalize(cross(across, toCamera));
        const float3 planeNormal = normal - axis * dot(normal, axis);
        const float planeNormalLength = max(length(planeNormal), 0.0001);
        const float normalCosine = saturate(dot(planeNormal, toCamera) / planeNormalLength);
        const float normalAngle = (dot(across, planeNormal) < 0.0 ? -1.0 : 1.0) * acos(normalCosine);

        // Nothing can be lower than the surface itself.
        const float lowestAhead = cos(normalAngle + Pi * 0.5);
        const float lowestBehind = cos(normalAngle - Pi * 0.5);
        float horizonAhead = lowestAhead;
        float horizonBehind = lowestBehind;
        [unroll] for (int step = 0; step < StepCount; ++step)
        {
            // The steps grow: near things cover more of the sky.
            const float part = (step + shift + 0.3) / StepCount;
            const int2 offset = int2(round(direction.xy * float2(1.0, -1.0) * (radiusInTexels * part * part + 2.0)));
            horizonAhead = RaiseHorizon(horizonAhead, lowestAhead, FindPoint(texel + offset, size) - surfacePoint, toCamera);
            horizonBehind =
                RaiseHorizon(horizonBehind, lowestBehind, FindPoint(texel - offset, size) - surfacePoint, toCamera);
        }

        visibility += planeNormalLength * (CalculateArc(acos(clamp(horizonAhead, -1.0, 1.0)), normalAngle) +
                                           CalculateArc(-acos(clamp(horizonBehind, -1.0, 1.0)), normalAngle));
    }

    PixelOutput output;
    output.visibilityAndDistance = float2(saturate(visibility / Constants.sliceCount), distance);

    return output;
}
