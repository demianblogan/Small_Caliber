// Draws the surface of brooks: turquoise and calm as in a cartoon, with white strips of foam that the current carries away. It
// lies half transparent over the bed.
//
// Everything is painted in the axes of the brook: X goes along the current, Y across it.

#include "GroundShape.hlsli"
#include "Lighting.hlsli"
#include "WaterNet.hlsli"

SamplerState MapSampler : register(s2); // Goes on with the edge behind it

// The rows of WaterData.h: four for every segment, and later one for every stone near it.
StructuredBuffer<float4> Rows : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
    float2 place : PLACE; // In the axes of the brook, in meters
    float ford : FORD;    // 1 in the middle of a ford
    nointerpolation float halfWidth : HALF_WIDTH;
    nointerpolation float speed : SPEED;
    nointerpolation uint firstStone : FIRST_STONE;
    nointerpolation uint stoneCount : STONE_COUNT;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

static const float FordWidening = 0.35; // To each side, in meters. The same number is in GroundMap.cpp

PixelInput VertexMain(uint vertex : SV_VertexID, uint segment : SV_InstanceID)
{
    static const float Margin = 0.9; // The banks are uneven, so the surface goes on under them. In meters
    static const float2 Corners[6] = {float2(0.0, 1.0), float2(1.0, 1.0),  float2(1.0, -1.0),
                                      float2(0.0, 1.0), float2(1.0, -1.0), float2(0.0, -1.0)};

    const float2 corner = Corners[vertex];
    const float4 end = Rows[segment * 4 + uint(corner.x)];
    const float4 numbers = Rows[segment * 4 + 2];
    const float4 properties = Rows[segment * 4 + 3];
    const float across = corner.y * (properties.w + FordWidening + Margin);

    PixelInput output;
    output.worldPosition = float3(end.x + end.z * across, WaterHeight, end.y + end.w * across);
    output.position = mul(Camera.viewProjection, float4(output.worldPosition, 1.0));
    output.place = float2(lerp(numbers.x, numbers.y, corner.x), across);
    output.ford = lerp(properties.x, properties.y, corner.x);
    output.halfWidth = properties.w;
    output.speed = properties.z;
    output.firstStone = uint(numbers.z);
    output.stoneCount = uint(numbers.w);

    return output;
}

// Soft random hills from 0 to 1, one for every unit.
float CalculateNoise(float2 place)
{
    static const float Side = 256.0; // Of the texture, see Water.cpp

    const Texture2D<float4> noiseTexture = ResourceDescriptorHeap[Ground.waterNoiseTexture];
    const float2 corner = floor(place);

    return noiseTexture.SampleLevel(SurfaceSampler, (corner + smoothstep(0.0, 1.0, place - corner) + 0.5) / Side, 0.0).r;
}

// The current is faster in the middle, and a pattern that is carried along would be torn more and more. So there are two of
// them that begin anew in turns, and always the one is seen that is not at its end.
struct Current
{
    float2 ways; // How far each of them has been carried, in meters
    float share; // Of the second one
};

Current CalculateCurrent(float speed)
{
    static const float Duration = 2.6; // In seconds

    const float phase = frac(Ground.time / Duration);

    Current current;
    current.ways = (float2(phase, frac(phase + 0.5)) - 0.5) * (Duration * speed);
    current.share = abs(1.0 - 2.0 * phase);

    return current;
}

float CalculateWaves(float2 place)
{
    return 0.6 * CalculateNoise(place * float2(1.3, 2.6)) + 0.28 * CalculateNoise(place * float2(2.9, 5.0) + 7.0) +
           0.12 * CalculateNoise(place * float2(6.5, 10.0) + 3.0);
}

float CalculateCarriedWaves(float2 place, Current current)
{
    return lerp(CalculateWaves(place - float2(current.ways.x, 0.0)),
                CalculateWaves(place + float2(17.3, 5.1) - float2(current.ways.y, 0.0)), current.share);
}

// Long strips along the current.
float CalculateStreaks(float2 place)
{
    static const float2 Scale = float2(0.55, 4.2);

    return CalculateNoise(place * Scale) * 0.65 + CalculateNoise(place * Scale * 2.3) * 0.35;
}

float CalculateCarriedStreaks(float2 place, Current current)
{
    return lerp(CalculateStreaks(place - float2(current.ways.x, 0.0)),
                CalculateStreaks(place + 9.0 - float2(current.ways.y, 0.0)), current.share);
}

// The net of light that the waves throw on the bed.
float CalculateLightNet(float2 place)
{
    float light = 0.0;
    [unroll] for (int layer = 0; layer < 2; ++layer)
    {
        place += float2(Ground.time * 0.25, -Ground.time * 0.17) * (layer == 0 ? 1.0 : -1.0);
        const float noise = CalculateNoise(place + 1.7 * CalculateNoise(place * 0.8 + 4.0));
        light += pow(1.0 - abs(2.0 * noise - 1.0), 7.0);
        place = place.yx * 1.6 + 3.0;
    }

    return light;
}

// What the stones do with the water at a point.
struct StoneWater
{
    float detour; // How far the strips are pushed aside
    float calm;   // 1 right behind a stone, where the water stands
    float foam;
    float swell; // The water is higher in front of a stone
};

void AddStone(inout StoneWater water, float2 place, float4 stone)
{
    const float Drift = Ground.time * 0.6; // The same everywhere, so nothing is torn. In meters

    const float radius = stone.z;
    const float id = stone.w * 7.3;
    const float2 way = place - stone.xy;
    const float distance = length(way);
    const float gap = distance - radius;

    const float squaredDistance = max(distance * distance, radius * radius * 0.8);
    water.detour += way.y * radius * radius / squaredDistance * exp(-max(sqrt(squaredDistance) - radius, 0.0) * 1.4);
    water.calm = max(water.calm, exp(-pow(abs(way.y) / (radius * 0.75), 2.0)) * smoothstep(0.0, 0.3, way.x) *
                                     exp(-max(way.x, 0.0) / (radius * 2.2)));

    // The water runs up against the front, falls back and breaks into pieces.
    const float front = smoothstep(0.25, -0.75, way.x / max(distance, 0.01));
    const float around = atan2(way.y, -way.x);
    const float beat =
        0.5 + 0.5 * sin(Ground.time * 2.5 + id + 2.0 * CalculateNoise(float2(around * 1.6 + id, Ground.time * 0.9)));
    const float lumps = CalculateNoise(float2(around * 3.2 + id, gap * 5.0 + Ground.time * 1.5)) * 0.6 +
                        CalculateNoise(float2(around * 8.0 + id, gap * 13.0 + Ground.time * 2.8)) * 0.4;
    const float reach = (0.05 + 0.17 * beat) * (0.35 + 0.65 * lumps) * front;
    water.foam = max(water.foam, (1.0 - smoothstep(reach * 0.55, reach + 0.02, gap)) *
                                     smoothstep(0.30, 0.52, lumps + 0.25 * front * beat) * step(0.02, reach));
    water.swell += front * exp(-pow(abs(gap - 0.20 - 0.05 * beat) / 0.10, 2.0)) * (0.5 + 0.5 * beat);

    // From both shoulders torn foam drifts away.
    const float along = way.x + radius * 0.3;
    if (along <= 0.0)
        return;

    const float strand = abs(way.y) - radius * (0.92 - 0.25 * smoothstep(0.0, 1.6, along)) - 0.05 * along -
                         0.10 * (CalculateNoise(float2(along * 1.9 - Drift * 1.1, id + sign(way.y) * 3.0)) - 0.5);
    const float torn = CalculateNoise(float2((along - Drift) * 2.4, way.y * 4.0 + id)) * 0.7 +
                       CalculateNoise(float2((along - Drift) * 5.5, way.y * 9.0 + id)) * 0.3;
    const float fade = exp(-along / 0.75);
    water.foam =
        max(water.foam, (1.0 - smoothstep(0.0, 0.10 + 0.05 * along, abs(strand))) *
                            smoothstep(0.60 - 0.36 * fade, 0.86 - 0.36 * fade, torn) * smoothstep(0.05, 0.30, fade) * 0.9);
}

// How much of a white cloud is mirrored at a point, from 0 to 1. The waves shake its edges. The clouds move with the same wind
// as their shadows, see CloudMap.hlsl.
float CalculateMirroredCloud(float3 worldPosition, float2 waveSlope)
{
    // Lower than real clouds, or the picture in the water would race away with every movement of the camera. In meters.
    static const float CloudHeight = 9.0;
    static const float SpotSize = 6.0; // The pattern of the wind begins anew after 1536 m: after 256 spots, as the noise does
    static const float Shaking = 0.9;

    const float3 fromCamera = normalize(worldPosition - Camera.position);
    const float2 ground = worldPosition.xz + fromCamera.xz / max(-fromCamera.y, 0.2) * CloudHeight + waveSlope * Shaking;
    const float2 place = (ground - Sky.cloudOffset) / SpotSize;
    const float density = CalculateNoise(place) * 0.68 + CalculateNoise(place * 2.0 + 31.0) * 0.32;

    return smoothstep(0.55, 0.67, density);
}

// The waves of shots and tanks at a place of the ground.
struct RunningWaves
{
    float height; // In meters
    float2 slope; // How steep it grows to +X and to +Z
    float foam;
};

float2 ReadRunningWaves(int2 cell)
{
    const Texture2D<float4> surfaceTexture = ResourceDescriptorHeap[Ground.waterSurfaceTexture];
    const float3 water = surfaceTexture.Load(int3(FindWaterTexel(cell), 0)).xyz;

    return float2(lerp(water.y, water.x, Ground.interpolationFactor), water.z);
}

// Goes smoothly through 16 cells, or their corners would be seen in the light. The weights and how they grow are those of a
// cubic curve.
RunningWaves CalculateRunningWaves(float2 ground)
{
    RunningWaves waves = (RunningWaves)0;
    const float2 place = ground / WaterCellSize - 0.5;
    const int2 cell = int2(floor(place));
    if (any(cell - 1 < Ground.firstWaterCell) || any(cell + 2 >= Ground.firstWaterCell + WaterCellCount))
        return waves;

    const float2 t = place - floor(place);
    const float2 rest = 1.0 - t;
    const float2 weights[4] = {rest * rest * rest / 6.0, (4.0 - 6.0 * t * t + 3.0 * t * t * t) / 6.0,
                               (4.0 - 6.0 * rest * rest + 3.0 * rest * rest * rest) / 6.0, t * t * t / 6.0};
    const float2 growths[4] = {-0.5 * rest * rest, -2.0 * t + 1.5 * t * t, 2.0 * rest - 1.5 * rest * rest, 0.5 * t * t};
    [unroll] for (int y = 0; y < 4; ++y)[unroll] for (int x = 0; x < 4; ++x)
    {
        const float2 water = ReadRunningWaves(cell + int2(x - 1, y - 1));
        waves.height += water.x * weights[x].x * weights[y].y;
        waves.slope += water.x * float2(growths[x].x * weights[y].y, weights[x].x * growths[y].y) / WaterCellSize;
        waves.foam += water.y * weights[x].x * weights[y].y;
    }

    return waves;
}

PixelOutput PixelMain(PixelInput input)
{
    static const float3 ShallowColor = float3(0.13, 0.56, 0.52);
    static const float3 DeepColor = float3(0.012, 0.25, 0.40);
    static const float3 AbyssColor = float3(0.006, 0.115, 0.235);
    static const float3 FoamColor = float3(0.86, 0.95, 0.95);

    const float2 ground = input.worldPosition.xz;
    const float depth = ReadGroundDepth(MapSampler, ground) + WaterHeight;
    if (depth <= -0.03)
        discard;

    // How far the bank is. Near it the uneven ground says it, farther away the width of the brook.
    const float steepness = max(length(ReadGroundSlope(MapSampler, ground)), 0.25);
    const float toEdge = input.halfWidth + FordWidening * input.ford - abs(input.place.y);
    const float toBank = lerp(depth / steepness, max(toEdge, 0.3), smoothstep(0.30, 0.70, toEdge));
    const float deep = smoothstep(0.0, 1.15, toBank) * (1.0 - 0.72 * input.ford);

    StoneWater stones = (StoneWater)0;
    for (uint index = 0; index < input.stoneCount; ++index)
        AddStone(stones, input.place, Rows[input.firstStone + index]);

    const float speed = input.speed * (0.45 + 0.55 * smoothstep(0.0, 1.0, toBank)) * (1.0 + 0.35 * input.ford);
    const Current current = CalculateCurrent(speed);
    const float2 place = float2(input.place.x, input.place.y - stones.detour);

    static const float Step = 0.05; // In meters
    static const float WaveHeight = 0.20;
    const float carried = CalculateCarriedWaves(place, current);
    const RunningWaves running = CalculateRunningWaves(ground);
    const float2 waveSlope = float2(CalculateCarriedWaves(place + float2(Step, 0.0), current) - carried,
                                    CalculateCarriedWaves(place + float2(0.0, Step), current) - carried) /
                                 Step * WaveHeight +
                             running.slope * 0.7;
    const float height = carried + stones.swell * 0.16 + running.height * 1.6;

    float3 color =
        lerp(ShallowColor, DeepColor, smoothstep(0.10, 0.95, deep)) * (0.82 + 0.42 * smoothstep(0.35, 0.70, height));

    // A river is so dark in its middle that everybody sees: nobody can drive there.
    const float abyss = smoothstep(0.45, 1.05, depth);
    color = lerp(color, AbyssColor * (0.80 + 0.5 * smoothstep(0.35, 0.70, height)), abyss);
    color += float3(0.04, 0.13, 0.13) * (1.0 - 0.75 * abyss) * CalculateLightNet(place * 1.1 - waveSlope) * 0.9;

    // From above water mirrors only a little. In the dark river it is seen best.
    static const float3 SkyColor = float3(0.16, 0.42, 0.66);
    static const float3 CloudColor = float3(0.42, 0.72, 0.90);
    const float cloud = CalculateMirroredCloud(input.worldPosition, waveSlope);
    color = lerp(color, SkyColor, 0.05 * deep);
    color = lerp(color, CloudColor, cloud * lerp(0.07, 0.23, abyss));

    // The strips are hollow, so they look like drawn lines.
    const float streaks = CalculateCarriedStreaks(place + running.slope * 0.25, current) * (1.0 - 0.35 * stones.calm) -
                          0.12 * smoothstep(0.03, 0.12, abs(running.height) + 0.4 * running.foam); // Waves tear them
    const float lines = smoothstep(0.665, 0.69, streaks) * (1.0 - smoothstep(0.72, 0.76, streaks) * 0.55);

    // At the bank the water comes and goes, with a second thin line before it.
    const float lap = 0.13 + 0.05 * sin(Ground.time * 1.5 + place.x * 1.3) +
                      0.10 * CalculateNoise(float2(place.x * 2.0 - Ground.time * 0.3, 2.0)) +
                      clamp(running.height * 1.5, -0.10, 0.30);
    const float secondLine = abs(toBank - lap - 0.16 - 0.05 * sin(Ground.time * 1.1 + place.x * 2.1));
    const float shore = (1.0 - smoothstep(lap - 0.03, lap, toBank)) + 0.55 * (1.0 - smoothstep(0.02, 0.05, secondLine));

    const float stoneFoam = smoothstep(0.22, 0.55, stones.foam) * (0.62 + 0.38 * smoothstep(0.5, 0.9, stones.foam));
    const float torn = CalculateNoise(ground * 5.0 + running.slope * 0.6) * 0.6 + CalculateNoise(ground * 13.0) * 0.4;
    const float runningFoam = smoothstep(1.0 - running.foam, 1.25 - running.foam, torn + 0.15) * 0.8;
    const float white = saturate(max(max(lines * 0.6, shore * 0.85), max(stoneFoam, runningFoam)));
    color = lerp(color, FoamColor, white);

    // The side of a wave that looks to the sun is lighter, the other one is darker.
    static const float SlopeContrast = 2.2;
    color *= clamp(1.0 - dot(running.slope, Sun.directionToSun.xz) * SlopeContrast, 0.55, 1.6);

    // The colors are those of the finished picture on a sunny day, so the light only makes them darker in the shadow.
    static const float LightShare = 0.62;
    const float3 up = float3(0.0, 1.0, 0.0);
    const float sunVisibility =
        CalculateSunVisibility(input.worldPosition, up, input.position.xy, 6, 8) * ReadCloudVisibility(input.worldPosition);
    const float3 light = Sun.color * (Sun.directionToSun.y / Pi * sunVisibility) + CalculateSky(up, 1.0) +
                         CalculateLampLight(input.worldPosition, up);

    // Small points where the waves mirror the sun.
    const float3 toView = normalize(Camera.position - input.worldPosition);
    const float3 glintNormal = normalize(float3(-waveSlope.x * 1.4, 1.0, -waveSlope.y * 1.4));
    const float glint = pow(saturate(dot(glintNormal, normalize(toView + Sun.directionToSun))), 240.0) * 0.15;

    // The bed is seen a little, more at the banks and in a ford.
    const float cover = 0.94 - 0.26 * (1.0 - deep) + 0.05 * abyss;

    PixelOutput output;
    output.color.rgb = color * light * LightShare + Sun.color * (glint * sunVisibility);
    output.color.a = max(cover, white) * smoothstep(-0.02, 0.05, toBank);

    return output;
}
