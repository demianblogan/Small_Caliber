// Fires. Each is a body of burning gas: the ray of every pixel goes through it in short steps and adds up what glows there.
// The gas rises all the time. Where the wind has carried it on its way comes from Fires.cpp.

#include "GroundShape.hlsli"
#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same struct is in Flame.h.
struct Flame
{
    float3 position;
    float height;
    float radius;
    float strength;
    float seed;
    float unused;
    float2 spine[8];
};

// The same struct is in ShaderConstants.h.
struct GlowConstants
{
    static const uint NoDepth = 0xFFFFFFFF;

    // From pixels of the target to pixels of the depth texture.
    float2 depthScale;

    // A place in the descriptor heap, or NoDepth where the video card compares the depth.
    uint depthTexture;

    // A place in the descriptor heap, see FlameNoise.h.
    uint noiseTexture;
};

ConstantBuffer<GlowConstants> Constants : register(b0);
StructuredBuffer<Flame> Flames : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
    nointerpolation uint flame : FLAME;

    // See Body.
    nointerpolation float3 middle : MIDDLE;
    nointerpolation float3 halfSize : HALF_SIZE;
};

// A body around the whole fire: the middle and the half sizes along the axes.
struct Body
{
    float3 middle;
    float3 halfSize;
};

static const int SpineCount = 8;
static const float SpineReach = 1.2; // In heights of the flame

Body CalculateBody(Flame flame)
{
    static const float Room = 1.45; // For the tongues at the sides

    float2 lowest = 0.0;
    float2 highest = 0.0;
    for (int index = 1; index < SpineCount; ++index)
    {
        lowest = min(lowest, flame.spine[index]);
        highest = max(highest, flame.spine[index]);
    }

    Body body;
    const float2 side = (lowest + highest) * 0.5;
    const float2 halfSide = flame.radius * Room + (highest - lowest) * 0.5;
    body.middle = flame.position + float3(side.x, flame.height * 0.5, side.y);
    body.halfSize = float3(halfSide.x, flame.height * 0.62, halfSide.y);

    return body;
}

// How far from the foot the gas is that has come so far, 0 at the foot and 1 at the tip. A smooth curve without corners.
float2 CalculateSpine(Flame flame, float way)
{
    const float place = saturate(way / SpineReach) * float(SpineCount - 1);
    const int nearest = int(round(place));
    const float offset = place - float(nearest); // From -0.5 to 0.5

    return flame.spine[max(nearest - 1, 0)] * (0.5 * (0.5 - offset) * (0.5 - offset)) +
           flame.spine[nearest] * (0.75 - offset * offset) +
           flame.spine[min(nearest + 1, SpineCount - 1)] * (0.5 * (0.5 + offset) * (0.5 + offset));
}

PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    const Body body = CalculateBody(Flames[index]);

    // In front of the body, or the square would not cover its edges.
    const float reach = length(body.halfSize);
    const float2 place = GetParticleCorner(corner) * reach;
    const float3 worldPosition =
        body.middle + GetPictureRight() * place.x + GetPictureUp() * place.y + GetDirectionToCamera() * reach;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.worldPosition = worldPosition;
    output.flame = index;
    output.middle = body.middle;
    output.halfSize = body.halfSize;

    return output;
}

// Soft lumps in space from 0 to 1, one for every unit. A fire needs very many of them, so they come from a picture: the next
// layer of the space lies a little aside in it, and its second color holds that layer already.
float CalculateFlameLumps(float3 place)
{
    // The same numbers are in FlameNoise.cpp.
    static const float Side = 256.0;
    static const float2 LayerShift = float2(37.0, 17.0);

    const Texture2D<float4> noiseTexture = ResourceDescriptorHeap[Constants.noiseTexture];
    const float3 corner = floor(place);
    const float3 share = smoothstep(0.0, 1.0, place - corner);
    const float2 texCoord = (corner.xy + LayerShift * corner.z + share.xy + 0.5) / Side;
    const float2 layers = noiseTexture.SampleLevel(SurfaceSampler, texCoord, 0.0).rg;

    return lerp(layers.x, layers.y, share.z);
}

// How much burning gas there is at a point, from 0 to 1. Y: how hot it is.
float2 CalculateGas(Flame flame, float3 place)
{
    const float way = (place.y - flame.position.y) / flame.height; // 0 at the foot, 1 at the tip
    if (way <= 0.0 || way >= SpineReach)
        return 0.0;

    // Seen from its own way, the gas rises straight.
    const float2 side = place.xz - flame.position.xz - CalculateSpine(flame, way);

    // A fire breathes: thick and thin parts rise one after the other, and the tip tears off again and again.
    static const float RisingSpeed = 3.1; // In meters per second, the same number is in Fires.cpp
    const float rising = way * flame.height - Ground.time * RisingSpeed;
    const float breath = CalculateFlameLumps(float3(rising * 0.9, flame.seed * 131.0, flame.seed * 57.0)) - 0.5;
    const float breathSize = 1.0 + breath * 1.1 * smoothstep(0.08, 0.6, way);
    const float width =
        breathSize * flame.radius * lerp(0.80, 1.05, smoothstep(0.0, 0.16, way)) * pow(saturate(1.15 - way), 0.55);

    // Most steps are so far outside that no whirl and no tongue reaches them. They cost nothing then.
    static const float MaxShift = 0.45; // Of the noise, which almost never comes to its ends
    static const float MaxTongue = 0.32;
    const float whirlSize = flame.radius * 1.7 * saturate(way * 1.5);
    const float curlSize = 0.10 + 0.22 * way;
    const float tongueSize = 0.9 + way * 2.0;
    const float reach = width * (1.0 + (MaxTongue * tongueSize - way * 0.30) / 1.05);
    if (length(side) > reach + (whirlSize + curlSize) * MaxShift)
        return 0.0;

    static const float Stretch = 0.50; // The gas is torn into pieces that are twice as long as wide
    const float3 flow = float3(side.x, rising * Stretch, side.y) + flame.seed * float3(61.0, 97.0, 173.0);

    // Large whirls push the whole gas aside, the more the higher it is. Small ones curl its edges.
    const float2 whirl = float2(CalculateFlameLumps(flow * 1.7 + 7.0), CalculateFlameLumps(flow * 1.7 + 31.0)) - 0.5;
    if (length(side + whirl * whirlSize) > reach + curlSize * MaxShift)
        return 0.0;

    const float2 curl = float2(CalculateFlameLumps(flow * 4.3 + 17.0), CalculateFlameLumps(flow * 4.3 + 53.0)) - 0.5;
    const float2 moved = side + whirl * whirlSize + curl * curlSize;

    // Ridges instead of round lumps: where two of them meet, a sharp tongue rises.
    const float coarse = 1.0 - abs(CalculateFlameLumps(flow * 2.4 + float3(whirl.x, 0.0, whirl.y) * 1.6) * 2.0 - 1.0);
    const float fine = 1.0 - abs(CalculateFlameLumps(flow * 6.1 + float3(curl.x, 0.0, curl.y) * 2.0) * 2.0 - 1.0);
    const float tongues = coarse * 0.66 + fine * 0.34;

    const float depth = 1.0 - length(moved) / max(width, 0.01);

    // Near the foot the gas is closed, higher up only the tongues are left.
    const float gas = depth * 1.05 + (tongues - 0.62) * tongueSize - way * 0.30;
    const float amount = smoothstep(0.0, 0.22, gas);

    return float2(amount, saturate(gas * 0.90 + 0.20 - way * 0.42));
}

// From dark red at the edges over orange to almost white yellow in the middle.
float3 CalculateFireColor(float heat)
{
    float3 color = lerp(float3(0.10, 0.018, 0.006), float3(1.30, 0.13, 0.010), smoothstep(0.02, 0.20, heat));
    color = lerp(color, float3(3.3, 0.62, 0.035), smoothstep(0.16, 0.42, heat));
    color = lerp(color, float3(5.2, 1.9, 0.20), smoothstep(0.40, 0.72, heat));

    return lerp(color, float3(7.5, 4.4, 1.3), smoothstep(0.74, 1.05, heat));
}

// The color is added to the picture. The alpha says how much of what is behind it disappears in the light.
// The depth is the one of the glowing part.
float4 CalculateFlame(PixelInput input, int maxStepCount, out float depth)
{
    depth = input.position.z;

    const Flame flame = Flames[input.flame];
    const float3 direction = normalize(input.worldPosition - Camera.position);

    // Where the ray goes through the body: seen in sizes of the body, it is a ball.
    const float3 start = (Camera.position - input.middle) / input.halfSize;
    const float3 ray = direction / input.halfSize;
    const float a = dot(ray, ray);
    const float b = dot(start, ray);
    const float c = dot(start, start) - 2.1; // A little larger than the box inside of it, without its corners
    const float root = b * b - a * c;
    if (root <= 0.0)
        return 0.0;

    const float first = (-b - sqrt(root)) / a;
    const float last = (-b + sqrt(root)) / a;

    // Small fires need fewer steps.
    static const float WantedStep = 0.06; // In meters
    const int stepCount = clamp(int(ceil((last - first) / WantedStep)), 8, maxStepCount);
    const float stepLength = (last - first) / float(stepCount);

    // Every pixel starts a little differently, so the steps leave no stripes. Not by a whole step: that would be grainy.
    const float shift = 0.3 + 0.4 * frac(52.9829189 * frac(dot(floor(input.position.xy), float2(0.06711056, 0.00583715))));

    const float density = 4.6 / (0.25 + flame.radius); // How much a meter of gas hides
    float3 light = 0.0;
    float clearness = 1.0;
    float distanceSum = 0.0;
    for (int number = 0; number < stepCount; ++number)
    {
        const float distance = first + (float(number) + shift) * stepLength;
        const float2 gas = CalculateGas(flame, Camera.position + direction * distance);
        if (gas.x <= 0.0)
            continue;

        const float covered = clearness * (1.0 - exp(-gas.x * density * stepLength));
        light += CalculateFireColor(gas.y) * covered;
        distanceSum += distance * covered;
        clearness -= covered;
        if (clearness < 0.02)
            break;
    }

    const float cover = 1.0 - clearness;
    if (cover < 0.003)
        return 0.0;

    // What stands in front of the glowing part hides it, and what stands behind it does not.
    const float3 middle = Camera.position + direction * (distanceSum / cover);
    const float4 picturePlace = mul(Camera.viewProjection, float4(middle, 1.0));
    depth = saturate(picturePlace.z / picturePlace.w);
    if (Constants.depthTexture != GlowConstants::NoDepth)
    {
        const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];
        if (depthTexture.Load(int3(input.position.xy * Constants.depthScale, 0)) > depth)
            return 0.0;
    }

    return float4(light, cover * 0.8) * saturate(flame.strength * 1.5);
}
