// Draws glowing streaks and balls. They are flat and turn to the camera, a streak around its own axis.

#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same struct is in Glow.h.
struct Glow
{
    float3 position;
    float halfLength;
    float3 direction; // Zero for a round glow
    float halfWidth;
    float3 color;
    float opacity;
};

StructuredBuffer<Glow> Glows : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // From -1 to 1, a streak points along Y
    nointerpolation float4 color : COLOR;
    nointerpolation uint isStreak : IS_STREAK;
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
    const bool isStreak = any(glow.direction != 0.0);
    const float2 place = GetParticleCorner(corner);
    const float3 along = isStreak ? glow.direction : GetPictureUp();
    const float3 across = isStreak ? normalize(cross(glow.direction, GetDirectionToCamera())) : GetPictureRight();
    const float3 worldPosition = glow.position + along * (place.y * glow.halfLength) + across * (place.x * glow.halfWidth) +
                                 GetDirectionToCamera() * Lift;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.color = float4(glow.color, glow.opacity);
    output.isStreak = isStreak ? 1 : 0;

    return output;
}

// The color is added to the picture. The alpha says how much of what is behind it disappears in the light.
PixelOutput PixelMain(PixelInput input)
{
    float3 color = input.color.rgb;
    float strength;
    float cover;
    if (input.isStreak != 0)
    {
        // Thin and dark at its end, almost white in the middle of its head.
        static const float3 White = float3(1.0, 0.95, 0.8);
        static const float HeadStart = 0.93;

        const float way = input.place.y * 0.5 + 0.5;
        const float middle = saturate(1.0 - abs(input.place.x) / max(pow(way, 0.8), 0.02));
        strength = pow(middle, 1.3) * way * (1.0 - smoothstep(HeadStart, 1.0, way));
        color = lerp(color, White * max(color.r, 1.0) * 1.4, strength * strength * 0.8);
        cover = 0.95;
    }
    else
    {
        const float middle = saturate(1.0 - length(input.place));
        strength = middle * middle;
        cover = 0.45;
    }

    PixelOutput output;
    output.color = float4(color * strength, strength * cover) * input.color.a;

    return output;
}
