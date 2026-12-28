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
};

ConstantBuffer<GroundConstants> Ground : register(b5);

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
