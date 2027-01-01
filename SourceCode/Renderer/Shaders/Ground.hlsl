// Draws the ground of the level with its light.

#include "GroundSurface.hlsli"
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

PixelInput VertexMain(uint vertex : SV_VertexID, uint piece : SV_InstanceID)
{
    PixelInput output;
    precise const float3 worldPosition = GetGroundVertex(vertex, piece);
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.worldPosition = worldPosition;

    return output;
}

Material UnpackMaterial(float4 color, float2 normal)
{
    Material material;
    material.color = color.rgb;
    material.height = color.a;
    material.slope = normal * 2.0 - 1.0;

    return material;
}

Material ReadMeadowOnce(float2 texCoord)
{
    const Texture2D<float4> colorTexture = ResourceDescriptorHeap[Ground.meadowColorTexture];
    const Texture2D<float2> normalTexture = ResourceDescriptorHeap[Ground.meadowNormalTexture];

    return UnpackMaterial(colorTexture.SampleBias(SurfaceSampler, texCoord, Camera.textureBias),
                          normalTexture.SampleBias(SurfaceSampler, texCoord, Camera.textureBias));
}

// The same square of 8 m again and again would be noticed at once. So a second copy, turned and moved, covers the first one in
// spots, and the higher blades of both stay in between.
Material ReadMeadow(float2 texCoord, float secondShare)
{
    static const float2x2 Turn = float2x2(0.7986, -0.6018, 0.6018, 0.7986);

    const Material first = ReadMeadowOnce(texCoord);
    Material second = ReadMeadowOnce(mul(Turn, texCoord) * 0.93 + 0.37);
    second.slope = mul(second.slope, Turn); // Turned back

    const float share = smoothstep(0.35, 0.65, secondShare + (second.height - first.height) * 0.5);

    Material material;
    material.color = lerp(first.color, second.color, share);
    material.height = lerp(first.height, second.height, share);
    material.slope = lerp(first.slope, second.slope, share);

    return material;
}

// How fast the texture coordinates change from pixel to pixel. Inside of a branch the card cannot find it out itself.
struct Footprint
{
    float2 alongX;
    float2 alongY;
};

// May be called in a branch.
Material ReadMaterial(uint colorIndex, uint normalIndex, float2 texCoord, Footprint footprint)
{
    const Texture2D<float4> colorTexture = ResourceDescriptorHeap[colorIndex];
    const Texture2D<float2> normalTexture = ResourceDescriptorHeap[normalIndex];

    return UnpackMaterial(colorTexture.SampleGrad(SurfaceSampler, texCoord, footprint.alongX, footprint.alongY),
                          normalTexture.SampleGrad(SurfaceSampler, texCoord, footprint.alongX, footprint.alongY));
}

// How much is seen of the meadow, the dirt and the sand. Where two of them meet, the higher one wins: blades hang over the
// earth, and stones look out of the sand.
float3 CalculateShares(float3 amounts, float3 heights)
{
    static const float Roughness = 0.75; // How far the materials reach into each other
    static const float Softness = 0.16;

    const float3 isThere = amounts > 0.0;
    const float3 levels = (amounts + (heights - 0.5) * Roughness) * isThere;
    const float highest =
        max(max(isThere.x > 0.0 ? levels.x : -1.0, isThere.y > 0.0 ? levels.y : -1.0), isThere.z > 0.0 ? levels.z : -1.0);
    const float3 shares = max(levels - highest + Softness, 0.0) * isThere;

    return shares / (shares.x + shares.y + shares.z);
}

// What tracks have done to the bare ground at a point.
struct Print
{
    float depth; // From 0 to 1
    float2 slope;
};

// The share of a material says how deep a track goes into it: sand is soft, dirt is hard.
Print ReadPrint(float2 place, float softness)
{
    static const float DepthInSand = 0.075; // In meters

    const Texture2D<float4> trackTexture = ResourceDescriptorHeap[Ground.trackTexture];
    float2 size;
    trackTexture.GetDimensions(size.x, size.y);
    const float2 pixel = Ground.mapSize / size;

    const float left = ReadTracks(MapSampler, place - float2(pixel.x, 0.0)).x;
    const float right = ReadTracks(MapSampler, place + float2(pixel.x, 0.0)).x;
    const float above = ReadTracks(MapSampler, place - float2(0.0, pixel.y)).x;
    const float below = ReadTracks(MapSampler, place + float2(0.0, pixel.y)).x;

    Print print;
    print.depth = saturate(-ReadTracks(MapSampler, place).x) * softness;
    print.slope = float2(left - right, above - below) / (2.0 * pixel) * (DepthInSand * softness);

    return print;
}

PixelOutput PixelMain(PixelInput input)
{
    static const float PatternLength = 8.0; // In meters, see Tools/Textures/MakeGroundTextures.py

    // Large areas are drier or darker than others.
    static const float SpotsLength = 64.0; // In meters
    static const float3 DryTint = float3(1.33, 1.11, 1.03);
    static const float3 DarkTint = float3(0.77, 0.84, 0.83);

    // Makes the painted meadow as fresh as the blades of Grass.hlsl.
    static const float3 FreshTint = float3(1.00, 1.14, 0.90);

    const float2 place = input.worldPosition.xz;
    const Texture2D<float4> spotTexture = ResourceDescriptorHeap[Ground.spotTexture];
    const float3 spots = spotTexture.Sample(SurfaceSampler, place / SpotsLength).rgb;

    const Texture2D<float4> mapTexture = ResourceDescriptorHeap[Ground.mapTexture];
    const float4 map = mapTexture.SampleLevel(MapSampler, place / Ground.mapSize + 0.5, 0.0);
    float3 amounts = float3(1.0 - max(map.r, map.g), map.r * (1.0 - map.g), map.g);

    // A field after the harvest is earth that is covered with straw. Its stubble stands where the grass would be.
    const float field = amounts.x * map.a;
    amounts.xy += float2(-field, field);

    const float2 texCoord = place / PatternLength;
    const float sharpness = exp2(Camera.textureBias);
    Footprint footprint;
    footprint.alongX = ddx(texCoord) * sharpness;
    footprint.alongY = ddy(texCoord) * sharpness;

    // The meadow is almost everywhere, so it is read without a branch: SampleGrad would make it slower. The other two are read
    // only where they are.
    Material meadow = ReadMeadow(texCoord, spots.b);
    meadow.color *= FreshTint * lerp(1.0, DryTint, spots.r) * lerp(1.0, DarkTint, spots.g);

    // The painted blades would look like noise between the thick ones of Grass.hlsl, so only a plain green is left of them. A
    // flat meadow has nothing else and keeps them.
    static const float3 PlainColor = float3(0.049, 0.125, 0.024);
    static const float PlainShare = 0.85;
    meadow.color = lerp(meadow.color, PlainColor * lerp(1.0, DryTint, spots.r), PlainShare * Ground.volumetricGrass);
    meadow.slope *= 1.0 - PlainShare * Ground.volumetricGrass;

    // The grass takes the light from the ground, so between the blades it is dark. Where they become fewer, at the edge of the
    // meadow, more light comes through.
    static const float GrassShade = 0.85;
    meadow.color *= 1.0 - GrassShade * Ground.volumetricGrass * smoothstep(0.25, 0.75, amounts.x);

    // Under a track the grass is torn, and the earth looks out.
    static const float3 TornColor = float3(0.060, 0.047, 0.024);
    const float pressed = length(ReadTracks(MapSampler, place).yz);
    const float torn = smoothstep(0.4, 0.9, pressed);
    meadow.color = lerp(meadow.color, TornColor, torn * lerp(0.45, 0.85, Ground.volumetricGrass));

    Material dirt = (Material)0;
    Material sand = (Material)0;
    [branch] if (amounts.y > 0.0)
    {
        dirt = ReadMaterial(Ground.dirtColorTexture, Ground.dirtNormalTexture, texCoord, footprint);
        dirt.color *= lerp(0.9, 1.1, spots.r);

        static const float3 StrawColor = float3(0.40, 0.265, 0.095);
        const float straw = field / amounts.y;
        dirt.color = lerp(dirt.color, StrawColor * lerp(0.55, 1.15, dirt.height) * lerp(0.85, 1.15, spots.g), 0.9 * straw);
        dirt.slope *= 1.0 - 0.5 * straw;
    }
    [branch] if (amounts.z > 0.0)
    {
        sand = ReadMaterial(Ground.sandColorTexture, Ground.sandNormalTexture, texCoord, footprint);
        sand.color *= lerp(0.95, 1.05, spots.r);
    }

    const float3 shares = CalculateShares(amounts, float3(meadow.height, dirt.height, sand.height));
    const float height = dot(shares, float3(meadow.height, dirt.height, sand.height));
    float2 slope = meadow.slope * shares.x + dirt.slope * shares.y + sand.slope * shares.z;

    // In the meadow the lying grass shows the track. If the meadow is flat, it gets a print, too.
    // Under water nothing is left of it.
    const float depth = map.b * MaxGroundDepth;
    const float wetness = smoothstep(0.02, 0.10, depth);
    const float softness = (1.0 - wetness) * (shares.z + 0.7 * shares.y + 0.7 * shares.x * (1.0 - Ground.volumetricGrass));
    Print print = (Print)0;
    [branch] if (pressed > 0.01 && softness > 0.0) print = ReadPrint(place, softness);
    slope = slope * (1.0 - 0.6 * print.depth) + print.slope;

    // The banks and the bed of a brook.
    float3 shapeNormal = float3(0.0, 1.0, 0.0);
    [branch] if (depth > 0.0)
    {
        const float2 bankSlope = ReadGroundSlope(MapSampler, place);
        slope += bankSlope;
        shapeNormal = normalize(float3(bankSlope.x, 1.0, bankSlope.y));
    }
    slope *= min(1.0, 0.9 / max(length(slope), 0.001));

    Surface surface;
    surface.position = input.worldPosition;
    surface.color = (meadow.color * shares.x + dirt.color * shares.y + sand.color * shares.z) * (1.0 - 0.35 * print.depth);
    surface.normal = float3(slope.x, sqrt(saturate(1.0 - dot(slope, slope))), slope.y);
    surface.shapeNormal = shapeNormal;
    static const float3 SootColor = float3(0.016, 0.014, 0.012);
    surface.color = lerp(surface.color, SootColor, 0.88 * ReadBurn(MapSampler, place));
    surface.color *= 1.0 - 0.45 * wetness; // Wet earth is dark and shines a little
    surface.roughness = lerp(0.95, 0.65, wetness);
    surface.metalness = 0.0;
    surface.isLeaf = false;

    // Between the blades it is darker, between stones only a little.
    surface.skyVisibility = 1.0 - (1.0 - smoothstep(0.0, 0.75, height)) * lerp(0.21, 0.75, shares.x);
    surface.skyVisibility *= 1.0 - 0.3 * print.depth;
    surface.sunVisibility = 1.0 - (1.0 - smoothstep(0.1, 0.6, height)) * 0.55 * shares.x;

    PixelOutput output;
    output.color = float4(CalculateLight(surface, input.position), 1.0);

    return output;
}
