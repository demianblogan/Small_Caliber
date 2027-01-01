// Draws the light that shows the player where to go and what to take: circles, round walls of light and outlines.

#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same numbers and the same struct are in Beacon.h.
static const uint RingKind = 0;
static const uint WallKind = 1;
static const uint OutlineKind = 2;

struct Beacon
{
    float3 position;
    float radius;
    float3 color;
    float opacity;
    uint kind;
    float width;
    float fill;
    float outlineStrength; // The line, a word that HLSL keeps for itself
    float height;
    float startAngle;
    float endAngle;
    float time;
    float tear;
    float3 unused;
    float4 halfAxes[3];
};

StructuredBuffer<Beacon> Beacons : register(t0);

struct PixelInput
{
    float4 position : SV_Position;

    // In meters from the middle. For a wall the angle and the height from 0 to 1.
    float2 place : PLACE;
    nointerpolation uint index : INDEX;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// How the camera sees a thing. At the side of the picture it does not look at it straight along its own axis.
struct Sight
{
    float3 right;
    float3 up;
    float3 towardsCamera;
};

Sight FindSight(float3 position)
{
    Sight sight;
    sight.towardsCamera = normalize(Camera.position - position);
    sight.right = normalize(cross(GetPictureUp(), sight.towardsCamera));
    sight.up = cross(sight.towardsCamera, sight.right);

    return sight;
}

// In meters, at a right angle to the sight.
float2 GetPicturePlace(Sight sight, float3 direction)
{
    return float2(dot(direction, sight.right), dot(direction, sight.up));
}

// For every kind: where a corner is in the world, and by how many meters its depth is nearer to the camera.

float3 PlaceRingCorner(Beacon beacon, float2 corner, out float2 place, out float lift)
{
    lift = 0.3; // Or the grass would cover it
    place = corner * (beacon.radius + beacon.width * 8.0);

    return beacon.position + float3(place.x, 0.0, -place.y);
}

float3 PlaceWallCorner(Beacon beacon, float2 corner, out float2 place, out float lift)
{
    lift = 0.0;

    // Both sides are seen, and the video card draws only triangles that are turned to the camera.
    const float middleAngle = (beacon.startAngle + beacon.endAngle) * 0.5;
    const float3 outwards = float3(cos(middleAngle), 0.0, sin(middleAngle));
    const float side = dot(outwards, GetDirectionToCamera()) > 0.0 ? -corner.x : corner.x;

    place = float2(lerp(beacon.startAngle, beacon.endAngle, side * 0.5 + 0.5), corner.y * 0.5 + 0.5);

    return beacon.position + float3(cos(place.x) * beacon.radius, place.y * beacon.height, sin(place.x) * beacon.radius);
}

float3 PlaceOutlineCorner(Beacon beacon, float2 corner, out float2 place, out float lift)
{
    const Sight sight = FindSight(beacon.position);
    float2 halfSize = beacon.width * 6.0;
    lift = 0.1; // Before the nearest corner of the box, so that the box does not cover its own light
    for (int axis = 0; axis < 3; ++axis)
    {
        halfSize += abs(GetPicturePlace(sight, beacon.halfAxes[axis].xyz));
        lift += abs(dot(beacon.halfAxes[axis].xyz, sight.towardsCamera));
    }
    place = corner * halfSize;

    return beacon.position + sight.right * place.x + sight.up * place.y;
}

PixelInput VertexMain(uint vertex : SV_VertexID, uint index : SV_InstanceID)
{
    const Beacon beacon = Beacons[index];
    const float2 corner = GetParticleCorner(vertex);

    PixelInput output;
    float3 worldPosition;
    float lift;
    if (beacon.kind == RingKind)
        worldPosition = PlaceRingCorner(beacon, corner, output.place, lift);
    else if (beacon.kind == WallKind)
        worldPosition = PlaceWallCorner(beacon, corner, output.place, lift);
    else
        worldPosition = PlaceOutlineCorner(beacon, corner, output.place, lift);
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.index = index;

    // Only the depth changes and not the place in the picture.
    const float4 nearer = mul(Camera.viewProjection, float4(worldPosition + GetDirectionToCamera() * lift, 1.0));
    output.position.z = nearer.z / nearer.w * output.position.w;

    return output;
}

// Soft light around a line: 1 on it, almost nothing two widths away.
float CalculateGlow(float distance, float width)
{
    const float share = distance / max(width, 1e-4);

    return exp(-share * share);
}

float CalculateRing(Beacon beacon, float2 place)
{
    const float distance = length(place);
    const float edgeDistance = distance - beacon.radius;
    float strength = CalculateGlow(edgeDistance, beacon.width) + 0.32 * CalculateGlow(edgeDistance, beacon.width * 4.0);

    // Brighter towards the edge, so the middle stays free for what stands there.
    const float way = saturate(distance / beacon.radius);
    strength += beacon.fill * (0.2 + 0.8 * way * way * way) * (1.0 - smoothstep(-0.4, 0.05, edgeDistance));

    if (beacon.tear > 0.0)
    {
        const float lumps =
            CalculateHills(place / max(distance, 1e-3) * 6.0 + 20.0 + float2(0.0, beacon.time)).x * 0.75 + 0.25;
        strength *= smoothstep(beacon.tear * 1.25 - 0.35, beacon.tear * 1.25 + 0.1, lumps) * (1.0 - beacon.tear);
    }

    return strength;
}

// A thin curtain: where the camera looks along it there is more of it behind a pixel.
float CalculateWall(Beacon beacon, float2 place)
{
    const float3 outwards = float3(cos(place.x), 0.0, sin(place.x));
    const float thickness = 1.0 / (abs(dot(outwards, GetDirectionToCamera())) + 0.25);

    // Around the whole circle without a seam, and upwards with the time.
    const float2 flow = float2(outwards.x, outwards.z) * 5.0 + 20.0;
    const float rising = place.y * beacon.height * 0.6 - beacon.time * 4.0;
    const float rays = CalculateHills(flow + rising * 0.35).x * 0.6 + CalculateHills(flow * 2.3 - rising * 0.2).x * 0.4;

    return smoothstep(0.0, 0.1, place.y) * pow(saturate(1.0 - place.y), 1.4) * (0.5 + rays) * thickness;
}

// How far a point is from the outline of the box, in meters. Negative inside.
float CalculateOutlineDistance(Beacon beacon, float2 place)
{
    const Sight sight = FindSight(beacon.position);
    float2 axes[3];
    for (int index = 0; index < 3; ++index)
        axes[index] = GetPicturePlace(sight, beacon.halfAxes[index].xyz);

    // The outline of a box has three pairs of parallel sides, one for each axis.
    float inside = -1e9;
    float outside = 1e9;
    for (int side = 0; side < 3; ++side)
    {
        const float2 axis = axes[side];
        const float halfLength = length(axis);
        if (halfLength < 1e-4)
            continue;

        const float2 normal = float2(-axis.y, axis.x) / halfLength;
        float2 middle = 0.0;
        for (int other = 0; other < 3; ++other)
            if (other != side)
                middle += axes[other] * (dot(axes[other], normal) < 0.0 ? -1.0 : 1.0);

        // Both sides of a pair look the same from the middle, so only the one next to the point matters.
        const float2 near = dot(place, normal) < 0.0 ? -place : place;
        const float2 way = near - middle;
        const float along = clamp(dot(way, axis) / (halfLength * halfLength), -1.0, 1.0);
        inside = max(inside, dot(way, normal));
        outside = min(outside, length(way - axis * along));
    }

    return inside < 0.0 ? inside : outside;
}

// The color is added to the picture. The alpha says how much of what is behind it disappears in the light.
PixelOutput PixelMain(PixelInput input)
{
    const Beacon beacon = Beacons[input.index];

    PixelOutput output;
    if (beacon.kind == OutlineKind)
    {
        static const float LineWidth = 0.035;              // In meters
        static const float3 White = float3(1.0, 1.0, 1.0); // The line is a little lighter than its light

        const float distance = CalculateOutlineDistance(beacon, input.place);
        const float pixelSize = max(length(float2(ddx(input.place.x), ddy(input.place.y))), 1e-5);
        float halo = exp(-abs(distance) / beacon.width);
        if (distance < 0.0)
            halo = beacon.fill > 0.0 ? max(halo, beacon.fill) : 0.0;
        const float cover = saturate(CalculateGlow(distance, max(LineWidth, pixelSize * 1.2)) * 1.2) * beacon.outlineStrength;
        const float3 lineColor = lerp(beacon.color, White * max(beacon.color.r, beacon.color.g), 0.15) * 1.1;
        output.color = float4(beacon.color * halo * 0.75 * (1.0 - cover) + lineColor * cover, cover) * beacon.opacity;
    }
    else
    {
        const float strength =
            beacon.kind == RingKind ? CalculateRing(beacon, input.place) : CalculateWall(beacon, input.place);
        output.color = float4(beacon.color * strength, 0.0) * beacon.opacity;
    }

    return output;
}
