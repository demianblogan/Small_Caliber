static const float Pi = 3.14159265;

// The same structs are in ShaderConstants.h.
struct InstanceData
{
    // Takes a point of the mesh to its place in the world.
    float4x4 world;

    // The color of the player.
    float3 paintColor;
    float unused;
};

struct BatchConstants
{
    // Places in the descriptor heap.
    uint colorTexture;
    uint surfaceTexture;
    uint normalTexture;

    // Where the copies start in the buffer of instances.
    uint firstInstance;
};

struct CameraConstants
{
    // Takes a point of the world to its place in the picture.
    float4x4 viewProjection;
    float3 position;
};

struct SunConstants
{
    // Takes a point of the world to its place in the shadow map.
    float4x4 viewProjection;
    float3 directionToSun;

    // A place in the descriptor heap, or NoShadowMap.
    uint shadowMap;

    // The size of a pixel of the shadow map in the world, in meters.
    float texelSize;
};

static const uint NoShadowMap = 0xFFFFFFFF;

ConstantBuffer<BatchConstants> Batch : register(b0);
ConstantBuffer<CameraConstants> Camera : register(b1);
ConstantBuffer<SunConstants> Sun : register(b2);
StructuredBuffer<InstanceData> Instances : register(t0);
SamplerState SurfaceSampler : register(s0);
SamplerComparisonState ShadowSampler : register(s1);

struct VertexInput
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 tangent : TANGENT;
    float2 texCoord : TEXCOORD;
    uint copy : SV_InstanceID; // Counts from 0 in every batch
};

struct PixelInput
{
    float4 position : SV_Position;
    float3 worldPosition : WORLD_POSITION;
    float3 worldNormal : NORMAL;
    float4 worldTangent : TANGENT;
    float2 texCoord : TEXCOORD;
    nointerpolation float3 paintColor : PAINT_COLOR;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

PixelInput VertexMain(VertexInput input)
{
    const InstanceData instance = Instances[Batch.firstInstance + input.copy];
    const float4 worldPosition = mul(instance.world, float4(input.position, 1.0));

    PixelInput output;
    output.position = mul(Camera.viewProjection, worldPosition);
    output.worldPosition = worldPosition.xyz;
    // TODO(Renderer): a mesh that is stretched and turned at once needs its own matrix for normals.
    output.worldNormal = mul((float3x3)instance.world, input.normal);
    output.worldTangent = float4(mul((float3x3)instance.world, input.tangent.xyz), input.tangent.w);
    output.texCoord = input.texCoord;
    output.paintColor = instance.paintColor;

    return output;
}

// The normal texture tells how small dents turn the surface. Its red axis goes along the tangent, green along the
// bitangent and blue straight out.
float3 CalculateNormal(PixelInput input)
{
    const Texture2D<float4> normalTexture = ResourceDescriptorHeap[Batch.normalTexture];
    const float3 detail = normalTexture.Sample(SurfaceSampler, input.texCoord).xyz * 2.0 - 1.0;

    const float3 normal = normalize(input.worldNormal);
    // Between the corners of a triangle the tangent is not exactly at a right angle to the normal.
    const float3 tangent = normalize(input.worldTangent.xyz - normal * dot(normal, input.worldTangent.xyz));
    const float3 bitangent = cross(normal, tangent) * input.worldTangent.w;

    return normalize(tangent * detail.x + bitangent * detail.y + normal * detail.z);
}

// TODO(Renderer): the light of the level instead of constants (0.3).
static const float3 SunColor = float3(3.5, 3.2, 2.75);
static const float3 SkyColor = float3(0.27, 0.34, 0.46);
static const float3 GroundColor = float3(0.08, 0.10, 0.04);

// The light that comes from a direction when there is no sun in it.
float3 CalculateSurroundings(float3 direction)
{
    return lerp(GroundColor, SkyColor, smoothstep(-0.3, 0.3, direction.y));
}

// The part of the sun that reaches a point: 0 in the shadow, 1 outside of it. The normal is the one of the triangle.
float CalculateSunVisibility(float3 worldPosition, float3 normal)
{
    if (Sun.shadowMap == NoShadowMap)
        return 1.0;

    // The back side is in its own shadow, whatever the normal texture says.
    if (dot(normal, Sun.directionToSun) <= 0.0)
        return 0.0;

    // A pixel of the shadow map covers a small area, but has only one depth. Without a step out of the surface it would
    // throw a shadow on itself.
    const float3 position = worldPosition + normal * (Sun.texelSize * 1.5);
    const float3 place = mul(Sun.viewProjection, float4(position, 1.0)).xyz;

    const Texture2D<float> shadowMap = ResourceDescriptorHeap[Sun.shadowMap];

    return shadowMap.SampleCmpLevelZero(ShadowSampler, place.xy * float2(0.5, -0.5) + 0.5, place.z);
}

// How much light a surface reflects like a mirror, the model that glTF uses (GGX). "Reflectance" is the part that is
// reflected when one looks straight at the surface; at a flat angle everything reflects more.
float3 CalculateReflection(float normalToLight, float normalToView, float normalToHalf, float roughness, float3 fresnel)
{
    const float alpha = roughness * roughness;
    const float alphaSquared = alpha * alpha;
    const float spread = normalToHalf * normalToHalf * (alphaSquared - 1.0) + 1.0;
    const float distribution = alphaSquared / (Pi * spread * spread);

    // Tiny bumps hide a part of each other. This already contains the division by 4 * normalToLight * normalToView.
    const float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
    const float visibility = 0.25 / ((normalToLight * (1.0 - k) + k) * (normalToView * (1.0 - k) + k));

    return distribution * visibility * fresnel;
}

PixelOutput PixelMain(PixelInput input)
{
    const Texture2D<float4> colorTexture = ResourceDescriptorHeap[Batch.colorTexture];
    const Texture2D<float4> surfaceTexture = ResourceDescriptorHeap[Batch.surfaceTexture];

    // The color texture holds everything that is not paint, its alpha is the amount of paint.
    const float4 color = colorTexture.Sample(SurfaceSampler, input.texCoord);
    const float3 baseColor = color.rgb + color.a * input.paintColor;
    const float3 surface = surfaceTexture.Sample(SurfaceSampler, input.texCoord).rgb;
    const float occlusion = surface.r;
    const float roughness = max(surface.g, 0.08); // A perfect mirror would show the sun as a point smaller than a pixel
    const float metalness = surface.b;

    const float3 normal = CalculateNormal(input);
    const float3 toView = normalize(Camera.position - input.worldPosition);
    const float3 halfway = normalize(toView + Sun.directionToSun);
    const float normalToLight = saturate(dot(normal, Sun.directionToSun));
    const float normalToView = max(dot(normal, toView), 0.001);

    // Metal reflects in its own color and has no other light; everything else reflects 4 % without a color.
    const float3 diffuseColor = baseColor * (1.0 - metalness);
    const float3 reflectance = lerp(0.04, baseColor, metalness);

    const float3 sunFresnel = reflectance + (1.0 - reflectance) * pow(1.0 - saturate(dot(toView, halfway)), 5.0);
    const float3 sunReflection =
        CalculateReflection(normalToLight, normalToView, saturate(dot(normal, halfway)), roughness, sunFresnel);
    const float sunVisibility = CalculateSunVisibility(input.worldPosition, normalize(input.worldNormal));
    const float3 sunLight =
        ((1.0 - sunFresnel) * diffuseColor / Pi + sunReflection) * SunColor * (normalToLight * sunVisibility);

    // A rough surface does not become a mirror even at a flat angle.
    const float3 flatReflectance = max(1.0 - roughness, reflectance);
    const float3 skyFresnel = reflectance + (flatReflectance - reflectance) * pow(1.0 - normalToView, 5.0);
    const float3 skyLight =
        (diffuseColor * CalculateSurroundings(normal) + skyFresnel * CalculateSurroundings(reflect(-toView, normal))) *
        occlusion;

    PixelOutput output;
    output.color = float4(sunLight + skyLight, 1.0);

    return output;
}
