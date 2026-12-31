// The rings that shots and explosions send over the grass and the leaves. GroundShape.hlsli must be included
// before: the rings are in its constants.

// How far the blasts push light things at a place of the ground, along X and Z. The wave runs outwards, and behind it the
// grass swings back once.
float2 CalculateBlast(float2 place, float time)
{
    // The same numbers are in ShockWaves.cpp.
    static const float Reach = 7.5; // In meters
    static const float Braking = 5.0;
    static const float DistanceLoss = 0.22; // For every meter

    static const float TimeLoss = 2.6;
    static const float Width = 0.9; // In meters

    float2 push = 0.0;
    for (uint index = 0; index < Ground.blastCount; ++index)
    {
        const float4 blast = Ground.blasts[index];
        const float age = time - blast.z;
        if (age <= 0.0)
            continue;

        const float2 way = place - blast.xy;
        const float distance = length(way);
        const float behind = Reach * (1.0 - exp(-age * Braking)) - distance;
        const float ring = exp(-behind * behind / (Width * Width)) * 3.6 + (behind > 0.0 ? 1.3 * cos(behind * 1.5) : 0.0);
        push += way / max(distance, 0.05) * (blast.w * exp(-distance * DistanceLoss - age * TimeLoss) * ring);
    }

    return push;
}
