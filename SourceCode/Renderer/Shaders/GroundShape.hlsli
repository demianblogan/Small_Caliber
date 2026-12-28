// Where the ground is, for all shaders that draw it.

// The same struct is in ShaderConstants.h.
struct GroundConstants
{
    // Takes a point of the world to its place in the previous picture.
    float4x4 previousViewProjection;

    // Places in the descriptor heap.
    uint meadowColorTexture;
    uint meadowNormalTexture;
    uint dirtColorTexture;
    uint dirtNormalTexture;
    uint sandColorTexture;
    uint sandNormalTexture;
    uint spotTexture;
    uint mapTexture;

    // In meters.
    float2 mapSize;

    // The wind now and in the previous frame, see Wind.h.
    float time;
    float previousTime;
    float2 largeGusts;
    float2 smallGusts;
    float2 previousLargeGusts;
    float2 previousSmallGusts;

    // A place in the descriptor heap, see TrackMap.h.
    uint trackTexture;

    // 1 if the blades of the grass are drawn, 0 for a flat meadow.
    float volumetricGrass;
    float2 unused;
};

ConstantBuffer<GroundConstants> Ground : register(b5);

// Where tracks have pressed the ground. X is its height: -1 in the deepest prints, above 0 where earth was pushed aside. Y and
// Z are the direction in which the grass lies, with a length from 0 to 1. All are 0 where nobody has driven.
float3 ReadTracks(SamplerState mapSampler, float2 place)
{
    const Texture2D<float4> trackTexture = ResourceDescriptorHeap[Ground.trackTexture];

    return (trackTexture.SampleLevel(mapSampler, place / Ground.mapSize + 0.5, 0.0).rgb * 1023.0 - 512.0) / 511.0;
}

static const uint GroundVertexCount = 6;

// The ground is one flat square around the middle of the level, far larger than any picture at its edge. Without a vertex
// buffer: the number of a vertex tells which corner of the two triangles it is.
float3 GetGroundCorner(uint vertex)
{
    static const float Reach = 250.0;
    static const float2 Corners[GroundVertexCount] = {
        float2(-1.0, 1.0), float2(1.0, 1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, -1.0), float2(-1.0, -1.0),
    };
    const float2 corner = Corners[vertex] * Reach;

    return float3(corner.x, 0.0, corner.y);
}
