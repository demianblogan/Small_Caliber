// Draws the ground of the level with its light.

#include "GroundShape.hlsli"
#include "Lighting.hlsli"

struct PixelInput
{
    // Exactly the same as in GroundMotion.hlsl, or the ground would not fit its own depth.
    precise float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// How a material looks at one point.
struct Material
{
    float3 color;
    float height; // From 0 to 1
    float2 slope; // How far the normal leans to +X and +Z
};

PixelInput VertexMain(uint vertex : SV_VertexID)
{
    PixelInput output;
    output.worldPosition = GetGroundCorner(vertex);
    output.position = mul(Camera.viewProjection, float4(output.worldPosition, 1.0));

    return output;
}

Material ReadMaterial(float2 texCoord)
{
    const Texture2D<float4> colorTexture = ResourceDescriptorHeap[Ground.colorTexture];
    const Texture2D<float2> normalTexture = ResourceDescriptorHeap[Ground.normalTexture];
    const float4 color = colorTexture.SampleBias(SurfaceSampler, texCoord, Camera.textureBias);

    Material material;
    material.color = color.rgb;
    material.height = color.a;
    material.slope = normalTexture.SampleBias(SurfaceSampler, texCoord, Camera.textureBias) * 2.0 - 1.0;

    return material;
}

// The same square of 8 m again and again would be noticed at once. So a second copy, turned and moved, covers the first one in
// spots, and the higher blades of both stay in between.
Material ReadMaterialWithoutRepeats(float2 place, float secondShare)
{
    static const float PatternLength = 8.0; // In meters, see Tools/Textures/MakeGroundTextures.py
    static const float2x2 Turn = float2x2(0.7986, -0.6018, 0.6018, 0.7986);

    const float2 texCoord = place / PatternLength;
    const Material first = ReadMaterial(texCoord);
    Material second = ReadMaterial(mul(Turn, texCoord) * 0.93 + 0.37);
    second.slope = mul(second.slope, Turn); // Turned back

    const float share = smoothstep(0.35, 0.65, secondShare + (second.height - first.height) * 0.5);

    Material material;
    material.color = lerp(first.color, second.color, share);
    material.height = lerp(first.height, second.height, share);
    material.slope = lerp(first.slope, second.slope, share);

    return material;
}

PixelOutput PixelMain(PixelInput input)
{
    // Large areas are drier or darker than others.
    static const float SpotsLength = 64.0; // In meters
    static const float3 DryTint = float3(1.33, 1.11, 1.03);
    static const float3 DarkTint = float3(0.77, 0.84, 0.83);

    const float2 place = input.worldPosition.xz;
    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    const float3 spots = spotTexture.Sample(SurfaceSampler, place / SpotsLength).rgb;
    const Material material = ReadMaterialWithoutRepeats(place, spots.b);

    Surface surface;
    surface.position = input.worldPosition;
    surface.color = material.color * lerp(1.0, DryTint, spots.r) * lerp(1.0, DarkTint, spots.g);
    surface.normal = float3(material.slope.x, sqrt(saturate(1.0 - dot(material.slope, material.slope))), material.slope.y);
    surface.shapeNormal = float3(0.0, 1.0, 0.0);
    surface.roughness = 0.95;
    surface.metalness = 0.0;

    // Between the blades it is darker.
    surface.skyVisibility = 0.25 + 0.75 * smoothstep(0.0, 0.75, material.height);
    surface.sunVisibility = 0.45 + 0.55 * smoothstep(0.1, 0.6, material.height);

    PixelOutput output;
    output.color = float4(CalculateLight(surface, input.position), 1.0);

    return output;
}
