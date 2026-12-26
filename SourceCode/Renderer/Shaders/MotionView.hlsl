// Shows for the developer how far every pixel has moved since the last frame. What stands still is gray. The color says where
// a pixel goes: red to the right, green to the lower left, blue to the upper left. The faster, the stronger is the color.

static const float Pi = 3.14159265;

// The same struct is in ShaderConstants.h.
struct MotionViewConstants
{
    // Places in the descriptor heap. The textures are as large as the picture.
    uint sceneTexture;
    uint motionTexture;
};

ConstantBuffer<MotionViewConstants> Constants : register(b0);

struct PixelInput
{
    float4 position : SV_Position;
};

struct PixelOutput
{
    float4 color : SV_Target0;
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
    const Texture2D<float4> sceneTexture = ResourceDescriptorHeap[Constants.sceneTexture];
    const Texture2D<float2> motionTexture = ResourceDescriptorHeap[Constants.motionTexture];
    float2 size;
    motionTexture.GetDimensions(size.x, size.y);

    const int3 texel = int3(input.position.xy, 0);
    const float brightness = dot(sceneTexture.Load(texel).rgb, float3(0.2126, 0.7152, 0.0722));
    const float gray = 0.6 * sqrt(brightness / (1.0 + brightness));

    // The texture says where the pixel was, so the way to the present place is the opposite.
    // The tape has a mark instead of a way, see TapeMotion.hlsl.
    static const float NoHistory = 2.0;
    const float2 motion = motionTexture.Load(texel);
    const float2 way = motion.x < NoHistory ? -motion * size : 0.0;
    const float speed = length(way);
    const float angle = speed > 0.0 ? atan2(way.y, way.x) : 0.0;
    const float3 direction = 0.5 + 0.5 * cos(angle - float3(0.0, 2.0, 4.0) * Pi / 3.0);

    // Half as strong at about one and a half pixels. What is less than a hundredth of a pixel comes from rounding.
    const float strength = speed > 0.01 ? 1.0 - exp(-speed * 0.5) : 0.0;

    PixelOutput output;
    output.color = float4(lerp(gray, direction * (0.4 + gray), strength), 1.0);

    return output;
}
