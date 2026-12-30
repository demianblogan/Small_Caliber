// Draws which part of the sun the clouds let through, as the sun sees the scene: all points on one of its rays share a pixel.
// The clouds are soft, so a small map is enough, and the scene only has to read it.

// The same structs are in ShaderConstants.h.
struct SunConstants
{
    // Takes a point of the world to its place in the shadow map.
    float4x4 viewProjection;
    float3 directionToSun;

    // A place in the descriptor heap, or NoShadowMap.
    uint shadowMap;

    // The sizes of the shadow map and of one of its pixels in the world, and the way from its depth 0 to 1. In meters.
    float mapWidth;
    float texelSize;
    float depthRange;

    // A place in the descriptor heap, see ShadowTiles.hlsl.
    uint shadowTiles;

    // With the brightness.
    float3 color;

    // A place in the descriptor heap, or NoCloudMap.
    uint cloudMap;
};

// The colors contain the brightness.
struct SkyConstants
{
    float3 zenithColor;
    float unused1;
    float3 horizonColor;
    float unused2;
    float3 groundColor;
    float unused3;

    // How far the wind has moved the clouds along X and Z, in meters.
    float2 cloudOffset;

    // The part of the sun that the clouds take away, from 0 to 1.
    float cloudShadowStrength;

    // The samples of the shadows and of the ambient occlusion are turned by this part of a full turn. With the TAA it differs
    // in every frame, so that fewer samples are enough.
    float sampleTurn;

    // 1 if the TAA puts several frames together, otherwise 0.
    uint areFramesMixed;

    // By how many meters the edge of a shadow becomes wider with every meter to the thing that throws it.
    float shadowSoftness;
    float2 unused4;
};

ConstantBuffer<SunConstants> Sun : register(b2);
ConstantBuffer<SkyConstants> Sky : register(b3);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // (0, 0) is the middle of the map, (1, 1) its upper right corner
};

struct PixelOutput
{
    float visibility : SV_Target0;
};

// One triangle that is larger than the map and covers all of it, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(3.0, -1.0), float2(-1.0, 3.0)};

    PixelInput output;
    output.position = float4(Corners[corner], 0.0, 1.0);
    output.place = Corners[corner];

    return output;
}

// A number from 0 to 1 for a corner of the pattern of the clouds, without any order that could be seen. It repeats after 64
// corners.
float GetCloudCorner(int2 corner)
{
    const uint2 wrapped = uint2(corner & 63);
    uint number = (wrapped.x * 73u + wrapped.y * 4096u + 17u) * 747796405u + 2891336453u;
    number = ((number >> ((number >> 28u) + 4u)) ^ number) * 277803737u;

    return ((number >> 22u) ^ number) / 4294967295.0;
}

// Soft hills and valleys between the corners.
float CalculateCloudLayer(float2 place)
{
    const int2 corner = int2(floor(place));
    const float2 part = place - corner;
    const float2 share = part * part * (3.0 - 2.0 * part);

    return lerp(lerp(GetCloudCorner(corner), GetCloudCorner(corner + int2(1, 0)), share.x),
                lerp(GetCloudCorner(corner + int2(0, 1)), GetCloudCorner(corner + int2(1, 1)), share.x), share.y);
}

// Where the ray of the sun through a place of the map meets the ground.
float2 FindGroundPlace(float2 place)
{
    // The first two rows of the matrix are the axes of the map, made shorter by half of its width.
    const float halfWidth = Sun.mapWidth * 0.5;
    const float3 right = Sun.viewProjection[0].xyz * halfWidth;
    const float3 up = Sun.viewProjection[1].xyz * halfWidth;
    const float2 meters = (place - float2(Sun.viewProjection[0].w, Sun.viewProjection[1].w)) * halfWidth;
    const float3 pointOnRay = right * meters.x + up * meters.y;

    return pointOnRay.xz - Sun.directionToSun.xz * (pointOnRay.y / Sun.directionToSun.y);
}

PixelOutput PixelMain(PixelInput input)
{
    // The largest spots, in meters. 64 of them are CloudPatternSize in SceneLight.h.
    static const float SpotSize = 24.0;

    const float2 place = (FindGroundPlace(input.place) - Sky.cloudOffset) / SpotSize;
    const float density =
        CalculateCloudLayer(place) * 0.57 + CalculateCloudLayer(place * 2.0) * 0.29 + CalculateCloudLayer(place * 4.0) * 0.14;

    PixelOutput output;
    output.visibility = 1.0 - Sky.cloudShadowStrength * smoothstep(0.45, 0.65, density);

    return output;
}
