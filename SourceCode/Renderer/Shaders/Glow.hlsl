// Draws glowing balls, streaks, flames and lumps of fire. They are flat and turn to the camera, a streak around its own axis.

#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same numbers and the same struct are in Glow.h.
static const uint BallKind = 0;
static const uint TailKind = 1;
static const uint TongueKind = 2;
static const uint FireKind = 3;

struct Glow
{
    float3 position;
    float halfLength;
    float3 direction; // For tails and tongues
    float halfWidth;
    float3 color;
    float opacity;
    uint kind;
    float seed; // From 0 to 1
    float age;  // From 0 to 1
    float unused;
};

// The same struct is in ShaderConstants.h.
struct GlowConstants
{
    static const uint NoDepth = 0xFFFFFFFF;

    // From pixels of the target to pixels of the depth texture.
    float2 depthScale;

    // A place in the descriptor heap, or NoDepth where the video card compares the depth.
    uint depthTexture;
};

ConstantBuffer<GlowConstants> Constants : register(b0);
StructuredBuffer<Glow> Glows : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // From -1 to 1, a streak points along Y
    nointerpolation float4 color : COLOR;
    nointerpolation uint kind : KIND;
    nointerpolation float seed : SEED;
    nointerpolation float age : AGE;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    // Towards the camera, or the thing in the middle would cover half of its glow.
    static const float Lift = 0.4;

    const Glow glow = Glows[index];
    const bool isStreak = glow.kind == TailKind || glow.kind == TongueKind;
    const float2 place = GetParticleCorner(corner);
    const float3 along = isStreak ? glow.direction : GetPictureUp();
    const float3 across = isStreak ? normalize(cross(glow.direction, GetDirectionToCamera())) : GetPictureRight();
    const float3 worldPosition = glow.position + along * (place.y * glow.halfLength) + across * (place.x * glow.halfWidth) +
                                 GetDirectionToCamera() * Lift;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.color = float4(glow.color, glow.opacity);
    output.kind = glow.kind;
    output.seed = glow.seed;
    output.age = glow.age;

    return output;
}

// Burning gas in lumps: almost white where it is hot, then yellow, red and at last dark soot. It hides what is behind it.
float4 CalculateFire(PixelInput input)
{
    const float2 start = float2(input.seed * 61.0, input.seed * 173.0);
    const float lumps = CalculateHills(start + input.place * 1.9).x * 0.6 +
                        CalculateHills(start.yx + input.place * 4.2 + input.age * 0.8).x * 0.4;
    const float distance = length(input.place);
    const float depth = 1.1 - distance - (1.0 - lumps) * 0.58 - input.age * input.age * 0.25;
    const float coverage = lerp(smoothstep(-0.05, 0.50, depth), smoothstep(0.0, 0.07, depth), 0.55);

    const float heat = (1.0 - input.age) * 1.05 - distance * 0.62 + (lumps - 0.5) * 1.05;
    float3 color = lerp(float3(0.030, 0.026, 0.024), float3(1.5, 0.22, 0.02), smoothstep(0.05, 0.35, heat));
    color = lerp(color, float3(3.4, 0.92, 0.07), smoothstep(0.28, 0.62, heat));
    color = lerp(color, float3(7.0, 4.0, 1.1), smoothstep(0.68, 1.10, heat));

    return float4(color, 1.0) * coverage;
}

// Whether something is in front of it. Depth is reversed: nearer means greater.
bool IsHidden(float4 position)
{
    if (Constants.depthTexture == GlowConstants::NoDepth)
        return false;

    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];

    return depthTexture.Load(int3(position.xy * Constants.depthScale, 0)) > position.z;
}

// The color is added to the picture. The alpha says how much of what is behind it disappears in the light.
PixelOutput PixelMain(PixelInput input)
{
    PixelOutput output;
    if (IsHidden(input.position))
    {
        output.color = 0.0;

        return output;
    }

    if (input.kind == FireKind)
    {
        output.color = CalculateFire(input) * input.color.a;

        return output;
    }

    float3 color = input.color.rgb;
    float strength;
    float cover;
    if (input.kind != BallKind)
    {
        // Almost white where it is brightest.
        static const float3 White = float3(1.0, 0.95, 0.8);
        const float way = input.place.y * 0.5 + 0.5;
        float whiteness;
        if (input.kind == TailKind)
        {
            // Thin and dark at its end.
            static const float HeadStart = 0.93;
            const float middle = saturate(1.0 - abs(input.place.x) / max(pow(way, 0.8), 0.02));
            strength = pow(middle, 1.3) * way * (1.0 - smoothstep(HeadStart, 1.0, way));
            whiteness = strength * strength * 0.8;
        }
        else
        {
            // Widest before its half, dark at its tip.
            const float middle = saturate(1.0 - abs(input.place.x) / max(sin(Pi * pow(way, 0.55)), 0.02));
            strength = smoothstep(0.0, 0.75, middle) * (1.0 - way * way);
            whiteness = pow(strength, 6.0) * 0.35;
        }
        color = lerp(color, White * max(color.r, 1.0) * 1.4, whiteness);
        cover = 0.95;
    }
    else
    {
        const float middle = saturate(1.0 - length(input.place));
        strength = middle * middle;
        cover = 0.45;
    }

    output.color = float4(color * strength, strength * cover) * input.color.a;

    return output;
}
