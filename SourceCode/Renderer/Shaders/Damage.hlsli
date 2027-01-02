// What shells and fire do to the surface of a model. Lighting.hlsli and MeshShape.hlsli must be included before.

#include "Noise.hlsli"

// How far a point of the surface is from the middle of a mark. 1 is the torn edge, which is never round.
float CalculateMarkDistance(HitMark mark, float3 meshPosition)
{
    const float3 offset = meshPosition - mark.position;
    const float distance = length(offset);
    const float3 direction = offset / max(distance, 0.001);
    const float edge = 0.62 + 0.55 * CalculateLumps(direction * 2.3 + mark.seed * 91.0) +
                       0.25 * CalculateLumps(direction * 6.0 + mark.seed * 37.0);

    return distance / (mark.radius * edge);
}

// How deep the metal is pressed in, and how high its edge stands up, in meters.
float CalculateDent(HitMark mark, float3 meshPosition)
{
    const float distance = CalculateMarkDistance(mark, meshPosition);
    const float edge = (distance - 1.05) / 0.17;

    return mark.radius * (0.16 * exp(-edge * edge) - 0.75 * (1.0 - smoothstep(0.0, 0.95, distance)));
}

// Bare metal becomes black as well when the whole thing burns.
void AddHitMark(HitMark mark, float burn, float3 meshPosition, float3x3 world, inout Surface surface)
{
    static const float SootReach = 3.6; // In radii of the mark
    if (length(meshPosition - mark.position) > mark.radius * SootReach)
        return;

    const float distance = CalculateMarkDistance(mark, meshPosition);
    const float lumps = CalculateLumps(meshPosition * 9.0 + mark.seed * 53.0);

    const float soot = saturate((1.0 - smoothstep(0.9, 3.2, distance)) * (0.55 + 0.75 * lumps + mark.burnt * 0.9));
    surface.color = lerp(surface.color, float3(0.014, 0.012, 0.011), soot * 0.94);
    surface.roughness = lerp(surface.roughness, 0.92, soot);
    surface.metalness *= 1.0 - soot;

    // All the rest is near the hole. The soot around it covers a much larger area.
    static const float DentReach = 1.55; // The edge of the dent ends there, see CalculateDent()
    if (distance > DentReach)
        return;

    // The edge has lost its paint and shines. In the middle it is dark.
    const float scratches = CalculateLumps(meshPosition * 42.0);
    const float bare = smoothstep(0.50, 0.72, distance) * (1.0 - smoothstep(1.0, 1.35, distance + lumps * 0.45)) * 0.9 *
                       (1.0 - 0.80 * max(mark.burnt, saturate(burn * 1.3)));
    surface.color = lerp(surface.color, float3(0.40, 0.385, 0.37) * (0.35 + 0.9 * scratches), bare);
    surface.roughness = lerp(surface.roughness, 0.38, bare);
    surface.metalness = lerp(surface.metalness, 0.75, bare);

    const float hole = 1.0 - smoothstep(0.25, 0.68, distance);
    surface.color = lerp(surface.color, float3(0.006, 0.005, 0.005), hole);
    surface.roughness = lerp(surface.roughness, 1.0, hole);
    surface.metalness *= 1.0 - hole;
    surface.skyVisibility *= 1.0 - hole * 0.8;

    // The normal follows from how fast the dent becomes deeper to every side.
    static const float Step = 0.008; // In meters
    const float middle = CalculateDent(mark, meshPosition);
    const float3 growth = float3(CalculateDent(mark, meshPosition + float3(Step, 0.0, 0.0)) - middle,
                                 CalculateDent(mark, meshPosition + float3(0.0, Step, 0.0)) - middle,
                                 CalculateDent(mark, meshPosition + float3(0.0, 0.0, Step)) - middle) /
                          Step;
    const float3 slope = mul(world, growth);
    surface.normal = normalize(surface.normal - (slope - surface.normal * dot(slope, surface.normal)));
}

// Fire takes the paint away in spots: first a little, at 1 all of it. Burnt metal and soot are left.
void AddBurn(float burn, float3 meshPosition, inout Surface surface)
{
    // The lumps are seldom near 0 or 1.
    static const float LowestLump = 0.2;
    static const float LumpRange = 0.6;
    static const float FineShare = 0.15;
    static const float Softness = 0.10;

    // The fine lumps only decide at the edges of the spots.
    const float reach = burn * 1.2 - 0.1;
    float lumps = CalculateLumps(meshPosition * 2.6) * 0.55 + CalculateLumps(meshPosition * 7.0) * 0.30;
    const float lowestShare = saturate((lumps - LowestLump) / LumpRange);
    const float highestShare = saturate((lumps + FineShare - LowestLump) / LumpRange);
    [branch] if (reach > lowestShare - Softness && reach < highestShare + Softness) lumps +=
        CalculateLumps(meshPosition * 21.0) * FineShare;
    else lumps += reach < lowestShare ? 0.0 : FineShare;

    const float share = saturate((lumps - LowestLump) / LumpRange);
    const float burnt = smoothstep(share - Softness, share + Softness, reach);

    float3 burntColor = 0.0;
    [branch] if (burnt > 0.0)
    {
        const float ash = CalculateLumps(meshPosition * 5.0 + 17.0);
        const float rust = smoothstep(0.60, 0.85, CalculateLumps(meshPosition * 3.7 + 41.0));
        burntColor = lerp(float3(0.016, 0.014, 0.013), float3(0.085, 0.072, 0.062), ash * ash);
        burntColor = lerp(burntColor, float3(0.120, 0.045, 0.016), rust * 0.6);
    }

    // What is left of the paint is dark of smoke.
    surface.color = lerp(surface.color * lerp(1.0, 0.45, burn), burntColor, burnt);
    surface.roughness = lerp(surface.roughness, 0.86, max(burnt, burn * 0.6));
    surface.metalness *= 1.0 - burnt * 0.8;
}

void AddDamage(InstanceData instance, float3 meshPosition, inout Surface surface)
{
    if (instance.burn > 0.0)
        AddBurn(instance.burn, meshPosition, surface);

    for (uint index = 0; index < instance.hitMarkCount; ++index)
    {
        const HitMark mark = Sky.hitMarks[instance.firstHitMark + index];
        if (mark.node == instance.node)
            AddHitMark(mark, instance.burn, meshPosition, (float3x3)instance.world, surface);
    }
}
