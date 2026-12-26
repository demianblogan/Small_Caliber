// The same struct is in Mark.h.
struct Mark
{
    float3 position;
    float ringWidth; // 0 for a rectangle
    float3 right;
    float halfWidth;
    float3 up;
    float halfHeight;
    float4 color;
    float endOpacity; // At the upper side, as a part of the one of the color
};

// The same struct is in ShaderConstants.h.
struct CameraConstants
{
    // Takes a point of the world to its place in the picture.
    float4x4 viewProjection;
    float3 position;

    // Added to the mip level of textures: below 0 they are sharper.
    float textureBias;

    // By how much the picture is moved, see Jitter.h.
    float2 jitter;
};

ConstantBuffer<CameraConstants> Camera : register(b1);
StructuredBuffer<Mark> Marks : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // On the mark, in meters from its middle
    nointerpolation float2 halfSize : HALF_SIZE;
    nointerpolation float ringWidth : RING_WIDTH;
    float4 color : COLOR;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// Two triangles for every mark, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    static const float2 Corners[] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
                                     float2(-1.0, -1.0), float2(1.0, 1.0),  float2(-1.0, 1.0)};

    // The smooth edge needs a pixel outside of the figure. In meters, more than that in any window.
    static const float Margin = 0.1;

    const Mark mark = Marks[index];
    const float2 halfSize = float2(mark.halfWidth, mark.halfHeight);
    const float2 place = Corners[corner] * (halfSize + Margin);
    const float3 worldPosition = mark.position + mark.right * place.x + mark.up * place.y;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = place;
    output.halfSize = halfSize;
    output.ringWidth = mark.ringWidth;
    output.color = mark.color;

    // 0 at the lower side and 1 at the upper one. The margin lies outside of both.
    const float way = place.y / (2.0 * halfSize.y) + 0.5;
    output.color.a *= lerp(1.0, mark.endOpacity, way);

    return output;
}

// Negative inside of the figure.
float CalculateDistanceToEdge(PixelInput input)
{
    if (input.ringWidth > 0.0)
    {
        const float halfRingWidth = input.ringWidth * 0.5;

        return abs(length(input.place) - (input.halfSize.x - halfRingWidth)) - halfRingWidth;
    }

    const float2 outside = abs(input.place) - input.halfSize;

    return length(max(outside, 0.0)) + min(max(outside.x, outside.y), 0.0);
}

PixelOutput PixelMain(PixelInput input)
{
    // How much of the pixel the figure covers: all of it half a pixel inside of the edge, nothing half a pixel outside.
    const float edgeDistance = CalculateDistanceToEdge(input);
    const float pixelSize = max(length(float2(ddx(edgeDistance), ddy(edgeDistance))), 1e-5);
    const float coverage = saturate(0.5 - edgeDistance / pixelSize);

    PixelOutput output;
    output.color = float4(input.color.rgb, saturate(input.color.a) * coverage);

    return output;
}
