// What all shaders know about the ground.

static const uint MaxBlastCount = 4;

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

    // A place in the descriptor heap, see Water.h.
    uint waterNoiseTexture;

    // Of the rings below.
    uint blastCount;

    // The waves on the water, see WaterNet.hlsli: a place in the descriptor heap, where the picture is between the last two
    // ticks, and the first cell of the net.
    uint waterSurfaceTexture;
    float interpolationFactor;
    int2 firstWaterCell;

    // X and Z of the middle, the time at which it began, and the power. See ShockWave.hlsli.
    float4 blasts[MaxBlastCount];

    // X and Z of where each of them blows to, 0 for all sides.
    float4 blastDirections[MaxBlastCount];
};

ConstantBuffer<GroundConstants> Ground : register(b5);

// Where tracks have pressed the ground. X is its height: -1 in the deepest prints, above 0 where earth was pushed aside. Y and
// Z are the direction in which the grass lies, with a length from 0 to 1. All are 0 where nobody has driven.
float3 ReadTracks(SamplerState mapSampler, float2 place)
{
    const Texture2D<float4> trackTexture = ResourceDescriptorHeap[Ground.trackTexture];

    return (trackTexture.SampleLevel(mapSampler, place / Ground.mapSize + 0.5, 0.0).rgb * 1023.0 - 512.0) / 511.0;
}

// How much explosions have burnt the ground there, from 0 to 1.
float ReadBurn(SamplerState mapSampler, float2 place)
{
    const Texture2D<float4> trackTexture = ResourceDescriptorHeap[Ground.trackTexture];

    return trackTexture.SampleLevel(mapSampler, place / Ground.mapSize + 0.5, 0.0).a;
}

// The same numbers are in GroundData.h and WaterData.h. In meters.
static const float MaxGroundDepth = 1.275;
static const float WaterHeight = -0.10;

// How deep the ground is dug out at a place, in meters. 0 almost everywhere.
float ReadGroundDepth(SamplerState mapSampler, float2 place)
{
    const Texture2D<float4> mapTexture = ResourceDescriptorHeap[Ground.mapTexture];

    return mapTexture.SampleLevel(mapSampler, place / Ground.mapSize + 0.5, 0.0).b * MaxGroundDepth;
}

// How fast the ground goes down there with every meter to +X and to +Z. So far a normal leans to these sides, too.
float2 ReadGroundSlope(SamplerState mapSampler, float2 place)
{
    static const float Step = 0.16; // In meters: a little more than a pixel of the map, or its steps would be seen

    return float2(ReadGroundDepth(mapSampler, place + float2(Step, 0.0)) -
                      ReadGroundDepth(mapSampler, place - float2(Step, 0.0)),
                  ReadGroundDepth(mapSampler, place + float2(0.0, Step)) -
                      ReadGroundDepth(mapSampler, place - float2(0.0, Step))) /
           (2.0 * Step);
}
