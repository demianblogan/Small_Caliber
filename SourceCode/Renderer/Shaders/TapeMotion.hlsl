// Marks in the texture of the motion where the tape is seen, so that the TAA takes only the new picture there. The tape is
// smooth by itself, and mixed with older pictures its words would become blurred and bold.

// The same struct is in Tape.h.
struct TapePiece
{
    float3 start; // In the middle of the tape
    float startPlace;
    float3 end;
    float endPlace;
    float3 up;
    float halfWidth;
    float startSkew;
    float endSkew;
    float startOpacity;
    float endOpacity;
    float areWordsTurned;
    float turnPlace;
    float2 unused;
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
StructuredBuffer<TapePiece> Pieces : register(t0);

struct PixelInput
{
    float4 position : SV_Position;
    float opacity : OPACITY;
};

struct PixelOutput
{
    float2 motion : SV_Target0;
};

// The same rectangle as in Tape.hlsl, with half of a smooth edge around it.
PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    static const float2 Corners[] = {float2(0.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
                                     float2(0.0, -1.0), float2(1.0, 1.0),  float2(0.0, 1.0)};

    const TapePiece piece = Pieces[index];
    const bool isEnd = Corners[corner].x > 0.5;
    static const float Margin = 0.02;
    const float height = Corners[corner].y * (piece.halfWidth + Margin);
    const float shift = height * (isEnd ? piece.endSkew : piece.startSkew);
    const float3 worldPosition =
        (isEnd ? piece.end : piece.start) + normalize(piece.end - piece.start) * shift + piece.up * height;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.opacity = isEnd ? piece.endOpacity : piece.startOpacity;

    return output;
}

PixelOutput PixelMain(PixelInput input)
{
    // Where the tape has almost faded out, what is behind it is seen.
    if (input.opacity < 0.5)
        discard;

    // From far outside of the picture, where there is no older color. The same number is in MotionView.hlsl.
    static const float2 NoHistory = 2.0;

    PixelOutput output;
    output.motion = NoHistory;

    return output;
}
