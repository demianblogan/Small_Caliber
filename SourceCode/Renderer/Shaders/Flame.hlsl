// Draws fires into the scene. See Flame.hlsli.

#include "Flame.hlsli"

struct PixelOutput
{
    float4 color : SV_Target0;
    float depth : SV_Depth;
};

PixelOutput PixelMain(PixelInput input)
{
    PixelOutput output;
    output.color = CalculateFlame(input, 32, output.depth);

    return output;
}
