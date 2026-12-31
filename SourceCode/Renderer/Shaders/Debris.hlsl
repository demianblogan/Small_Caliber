// Draws clods of earth, chips of stone, splinters of wood, torn blades of grass, leaves, drops and sheets of water that fly
// through the air or lie on the ground.

#include "Lighting.hlsli"
#include "Particle.hlsli"

// The same numbers are in DebrisPiece.h.
static const uint ClodKind = 0;
static const uint LeafKind = 2;
static const uint DropKind = 3;
static const uint ChipKind = 4;
static const uint SplinterKind = 5;
static const uint SheetKind = 6;

// The same struct is in DebrisPiece.h.
struct DebrisPiece
{
    float3 position;
    float radius;
    float3 color;
    float turn; // In the picture, in radians
    float seed; // From 0 to 1
    uint kind;
    float heat; // From 0 to 1
    float age;  // From 0 to 1
    float3 direction;
    float widthShare;
};

StructuredBuffer<DebrisPiece> Pieces : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE;               // On the piece, about from -1 to 1
    nointerpolation float2 turn : TURN; // The sine and the cosine
    nointerpolation float3 color : COLOR;
    nointerpolation float seed : SEED;
    nointerpolation uint kind : KIND;
    nointerpolation float heat : HEAT;
    nointerpolation float age : AGE;
    nointerpolation float sunVisibility : SUN_VISIBILITY;
    nointerpolation float3 lampLight : LAMP_LIGHT;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

float2x2 GetTurn(float2 sineAndCosine)
{
    return float2x2(sineAndCosine.y, -sineAndCosine.x, sineAndCosine.x, sineAndCosine.y);
}

PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    // Room for the smooth edge.
    static const float Margin = 1.35;

    const DebrisPiece piece = Pieces[index];
    const float2 place = GetParticleCorner(corner) * Margin;

    PixelInput output;
    sincos(piece.turn, output.turn.x, output.turn.y);

    // A sheet is stretched along its way, as far as the picture shows it.
    float2 size = 1.0;
    if (piece.kind == SheetKind)
    {
        const float2 way = float2(dot(piece.direction, GetPictureRight()), dot(piece.direction, GetPictureUp()));
        const float length_ = max(length(way), 0.001);
        output.turn = float2(-way.x, way.y) / length_;
        size = float2(piece.widthShare, lerp(piece.widthShare, 1.0, saturate(length_)));
    }

    // In front of its middle, so that the ground does not cut off a half of it.
    const float2 turnedPlace = mul(GetTurn(output.turn), place * size);
    const float3 worldPosition = piece.position + ConvertToWorld(float3(turnedPlace, 1.0)) * piece.radius;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.color = piece.color;
    output.seed = piece.seed;
    output.kind = piece.kind;
    output.heat = piece.heat;
    output.age = piece.age;
    output.sunVisibility = CalculateParticleSunVisibility(piece.position);
    output.lampLight = CalculateLampLight(piece.position, float3(0.0, 1.0, 0.0));

    return output;
}

// An uneven shape with five sides that is different for every seed. X is the distance to the nearest side, negative inside,
// the others are the direction in which this side looks.
float3 FindNearestSide(float2 place, float seed)
{
    static const int SideCount = 5;
    static const float SideTurn = 6.2831853 / SideCount;

    const int number = int(seed * 997.0);
    float3 nearest = float3(-9.0, 0.0, 1.0);
    for (int side = 0; side < SideCount; ++side)
    {
        const float angle = (side + 0.75 * CalculateRandomNumber(int2(number, side))) * SideTurn;
        const float distance = 0.45 + 0.45 * CalculateRandomNumber(int2(number, side + 31));
        const float2 direction = float2(cos(angle), sin(angle));
        const float gap = dot(place, direction) - distance;
        if (gap > nearest.x)
            nearest = float3(gap, direction);
    }

    return nearest;
}

// Water in the air: lumps and threads that are eaten away with the time.
float4 CalculateSheet(PixelInput input, float3 light)
{
    static const float3 ThinColor = float3(0.34, 0.58, 0.66);
    static const float3 ThickColor = float3(0.93, 0.97, 1.00);
    static const float Opacity = 0.85;

    const float2 start = float2(input.seed * 61.0, input.seed * 173.0);
    const float lumps = CalculateHills(start + input.place * float2(3.0, 2.2)).x * 0.45 +
                        CalculateHills(start.yx + input.place * float2(8.0, 6.0)).x * 0.55;
    const float depth = (1.0 - length(input.place)) * 0.75 - (1.0 - lumps) * 1.25 + 0.55 - input.age * input.age * 0.6;

    return float4(lerp(ThinColor, ThickColor, smoothstep(0.02, 0.30, depth)) * light, smoothstep(0.0, 0.30, depth) * Opacity);
}

// Negative inside of the figure.
float CalculateDistanceToEdge(PixelInput input)
{
    // As a part of the length.
    static const float ShredWidth = 0.28;
    static const float LeafWidth = 0.55;

    if (input.kind == DropKind)
        return length(input.place) - 0.9;

    if (input.kind == ChipKind)
        return FindNearestSide(input.place, input.seed).x;

    if (input.kind != ClodKind)
        return abs(input.place.x) - (input.kind == LeafKind ? LeafWidth : ShredWidth) * (1.0 - input.place.y * input.place.y);

    // An uneven circle: the hills are read along a small circle, so they fit together where it closes.
    const float2 direction = input.place / max(length(input.place), 0.001);
    const float unevenness = CalculateHills(float2(input.seed * 61.0, input.seed * 173.0) + direction * 1.6).x;

    return length(input.place) - (0.72 + 0.28 * unevenness);
}

PixelOutput PixelMain(PixelInput input)
{
    static const float ShredWrap = 0.5;

    // How much of the pixel the piece covers, as in Mark.hlsl. Pieces are only a few pixels large, so this matters.
    const float edgeDistance = CalculateDistanceToEdge(input);
    const float pixelSize = max(length(float2(ddx(edgeDistance), ddy(edgeDistance))), 1e-5);
    const float coverage = saturate(0.5 - edgeDistance / pixelSize);

    float3 normal = float3(0.0, 1.0, 0.0);
    float sunShare = saturate((dot(normal, Sun.directionToSun) + ShredWrap) / (1.0 + ShredWrap));
    if (input.kind == ClodKind)
    {
        const float2 side = mul(GetTurn(input.turn), input.place);
        normal = ConvertToWorld(normalize(float3(side, sqrt(max(1.0 - dot(side, side), 0.05)))));
        sunShare = saturate(dot(normal, Sun.directionToSun));
    }
    else if (input.kind == ChipKind)
    {
        // A flat top and sides that fall away from it.
        static const float BevelWidth = 0.26;
        const float3 side = FindNearestSide(input.place, input.seed);
        const float2 lean =
            side.x < -BevelWidth ? float2(sin(input.seed * 997.0), cos(input.seed * 1291.0)) * 0.35 : side.yz * 1.1;
        normal = ConvertToWorld(normalize(float3(mul(GetTurn(input.turn), lean), 1.0)));
        sunShare = saturate(dot(normal, Sun.directionToSun));
    }
    const float3 light = Sun.color / Pi * (sunShare * input.sunVisibility) + CalculateSky(normal, 1.0) + input.lampLight;

    PixelOutput output;
    static const float3 HeatColor = float3(4.5, 0.75, 0.06);
    if (input.kind == SheetKind)
        output.color = CalculateSheet(input, light);
    else
        output.color = float4(input.color * light + HeatColor * input.heat, coverage);

    return output;
}
