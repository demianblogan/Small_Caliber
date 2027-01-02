// Draws fires once more for the bloom. That picture is small and becomes blurred, so large steps are enough. It has no
// depth of its own.

#include "Flame.hlsli"

float4 PixelMain(PixelInput input)
    : SV_Target0
{
    return CalculateFlame(input, 12);
}
