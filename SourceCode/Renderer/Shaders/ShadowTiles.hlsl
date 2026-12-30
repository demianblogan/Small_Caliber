// Finds the point next to the sun in every square of 16 x 16 pixels of the shadow map. Where nothing is above a point, the
// scene sees it from these few numbers and does not have to search in the shadow map.

// The same struct is in ShaderConstants.h.
struct ShadowTilesConstants
{
    // A place in the descriptor heap. The texture is 16 times as large as the target of this pass.
    uint shadowMap;
};

ConstantBuffer<ShadowTilesConstants> Constants : register(b0);

// One bit for every tile: whether anything is there, see ShadowTiles.h. Reading the whole shadow map would take as long as is
// saved by the tiles.
StructuredBuffer<uint> UsedTiles : register(t0);
SamplerState PictureSampler : register(s2);

struct PixelInput
{
    float4 position : SV_Position;
};

struct PixelOutput
{
    float depth : SV_Target0;
};

// One triangle that is larger than the picture and covers all of it, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};

    PixelInput output;
    output.position = float4(Corners[corner], 0.0, 1.0);

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    static const uint TileSize = 16;

    static const uint TileCount = 128; // At a side

    PixelOutput output;
    output.depth = 0.0;
    const uint2 tile = uint2(input.position.xy);
    if ((UsedTiles[(tile.y * TileCount + tile.x) / 32] >> (tile.x % 32) & 1) == 0)
        return output;

    const Texture2D<float> shadowMap = ResourceDescriptorHeap[Constants.shadowMap];
    float2 size;
    shadowMap.GetDimensions(size.x, size.y);

    // One reading brings four pixels. Depth is reversed, so the largest is next to the sun.
    const float2 corner = float2(tile * TileSize);
    float4 depths = 0.0;
    [unroll] for (int y = 1; y < TileSize; y += 2)[unroll] for (int x = 1; x < TileSize; x += 2) depths =
        max(depths, shadowMap.GatherRed(PictureSampler, (corner + float2(x, y)) / size));

    output.depth = max(max(depths.x, depths.y), max(depths.z, depths.w));

    return output;
}
