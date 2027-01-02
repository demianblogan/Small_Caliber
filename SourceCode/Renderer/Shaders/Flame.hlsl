// Draws fires into the picture of the soft effects. See Flame.hlsli.

#include "Flame.hlsli"

float4 PixelMain(PixelInput input)
    : SV_Target0
{
    return CalculateFlame(input, 32);
}
