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

// The same struct is in ShaderConstants.h.
struct TapeConstants
{
    static const uint NoDepth = 0xFFFFFFFF;

    // From pixels of the picture to pixels of the depth texture.
    float2 depthScale;

    // Of the depth texture, in its pixels.
    float2 depthJitter;

    // A place in the descriptor heap, or NoDepth where the video card compares the depth.
    uint depthTexture;
};

ConstantBuffer<TapeConstants> Constants : register(b0);
ConstantBuffer<CameraConstants> Camera : register(b1);
StructuredBuffer<TapePiece> Pieces : register(t0);
SamplerState PictureSampler : register(s2);

struct PixelInput
{
    float4 position : SV_Position;
    float2 place : PLACE; // On the piece: from its start and up from its middle, in meters
    nointerpolation uint index : INDEX;
};

struct PixelOutput
{
    float4 color : SV_Target0;
};

// All lengths are in meters, all colors in linear numbers.
static const float PatternLength = 9.0; // As in Tape.h
static const float StripeDistance = PatternLength / 16.0;

// The sun does not light the tape. These are chosen so that the curve ACES turns them into (0.63, 0.008, 0.005) and 0.90.
static const float3 Red = float3(0.5217, 0.0167, 0.0122);
static const float3 White = float3(1.7713, 1.7713, 1.7713);

static const float Opacity = 0.95;

// Two triangles for every piece, without a vertex buffer.
PixelInput VertexMain(uint corner : SV_VertexID, uint index : SV_InstanceID)
{
    static const float2 Corners[] = {float2(0.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
                                     float2(0.0, -1.0), float2(1.0, 1.0),  float2(0.0, 1.0)};

    // The smooth edge needs a pixel outside of the tape, see Mark.hlsl.
    static const float Margin = 0.1;

    // The ends are taken as they are, not calculated: then neighbors meet without a gap.
    const TapePiece piece = Pieces[index];
    const bool isEnd = Corners[corner].x > 0.5;
    const float height = Corners[corner].y * (piece.halfWidth + Margin);
    const float shift = height * (isEnd ? piece.endSkew : piece.startSkew);
    const float3 way = piece.end - piece.start;
    const float3 worldPosition = (isEnd ? piece.end : piece.start) + normalize(way) * shift + piece.up * height;

    PixelInput output;
    output.position = mul(Camera.viewProjection, float4(worldPosition, 1.0));
    output.place = float2((isEnd ? length(way) : 0.0) + shift, height);
    output.index = index;

    return output;
}

// --- Letters ---------------------------------------------------------------------------------------------------------
// They are drawn like the marks: by the distance to their edge, negative inside. A letter consists of straight bars around
// the point (0, 0), so it needs no texture and is sharp at any size.

static const float2 HalfLetter = float2(0.18, 0.27);
static const float BarWidth = 0.115;
static const float2 BarMiddle = HalfLetter - BarWidth * 0.5; // The line in the middle of the outer bars

float CalculateDistanceToBox(float2 place, float2 middle, float2 halfSize)
{
    const float2 outside = abs(place - middle) - halfSize;

    return max(outside.x, outside.y);
}

// The bar has no ends: they are cut off by the box around the letter.
float CalculateDistanceToSlantedBar(float2 place, float2 from, float2 to)
{
    const float2 direction = normalize(to - from);
    const float2 way = place - from;

    return abs(way.x * direction.y - way.y * direction.x) - BarWidth * 0.5;
}

float CalculateDistanceToUpright(float2 place, float x)
{
    return CalculateDistanceToBox(place, float2(x, 0.0), float2(BarWidth * 0.5, HalfLetter.y));
}

float CalculateDistanceToCrossbar(float2 place, float y)
{
    return CalculateDistanceToBox(place, float2(0.0, y), float2(HalfLetter.x, BarWidth * 0.5));
}

float CalculateDistanceToFrame(float2 place, float2 middle, float2 halfSize)
{
    const float distanceToBox = CalculateDistanceToBox(place, middle, halfSize);

    return max(distanceToBox, -(distanceToBox + BarWidth));
}

float CutToLetter(float2 place, float edgeDistance)
{
    return max(edgeDistance, CalculateDistanceToBox(place, 0.0, HalfLetter));
}

float DrawE(float2 place)
{
    const float crossbars = min(CalculateDistanceToCrossbar(place, 0.0), CalculateDistanceToCrossbar(place, BarMiddle.y));

    return min(min(crossbars, CalculateDistanceToCrossbar(place, -BarMiddle.y)),
               CalculateDistanceToUpright(place, -BarMiddle.x));
}

float DrawN(float2 place)
{
    const float slanted =
        CalculateDistanceToSlantedBar(place, float2(-BarMiddle.x, HalfLetter.y), float2(BarMiddle.x, -HalfLetter.y));

    return min(CutToLetter(place, slanted),
               min(CalculateDistanceToUpright(place, -BarMiddle.x), CalculateDistanceToUpright(place, BarMiddle.x)));
}

float DrawO(float2 place)
{
    return CalculateDistanceToFrame(place, 0.0, HalfLetter);
}

float DrawR(float2 place)
{
    // The upper part is a frame that ends a little below the middle.
    static const float FrameBottom = -0.05;
    const float2 halfFrame = float2(HalfLetter.x, (HalfLetter.y - FrameBottom) * 0.5);
    const float frame = CalculateDistanceToFrame(place, float2(0.0, FrameBottom + halfFrame.y), halfFrame);
    const float slanted = CalculateDistanceToSlantedBar(place, float2(0.0, FrameBottom), float2(BarMiddle.x, -HalfLetter.y));
    const float leg = max(CutToLetter(place, slanted), place.y - FrameBottom);

    return min(min(frame, leg), CalculateDistanceToUpright(place, -BarMiddle.x));
}

float DrawT(float2 place)
{
    return min(CalculateDistanceToCrossbar(place, BarMiddle.y), CalculateDistanceToUpright(place, 0.0));
}

float DrawY(float2 place)
{
    // Both arms at once, because the letter is the same on the left and on the right.
    static const float ArmBottom = -0.03;
    const float2 mirrored = float2(abs(place.x), place.y);
    const float slanted = CalculateDistanceToSlantedBar(mirrored, float2(0.0, ArmBottom), float2(BarMiddle.x, HalfLetter.y));
    const float arms = max(CutToLetter(place, slanted), ArmBottom - place.y);
    const float bottom = (ArmBottom + 0.05 - HalfLetter.y) * 0.5;
    const float leg = CalculateDistanceToBox(place, float2(0.0, bottom), float2(BarWidth * 0.5, bottom + HalfLetter.y));

    return min(arms, leg);
}

// "NO ENTRY" around the point (0, 0).
float CalculateDistanceToWords(float2 place)
{
    float result = DrawN(place - float2(-1.505, 0.0));
    result = min(result, DrawO(place - float2(-1.035, 0.0)));
    result = min(result, DrawE(place - float2(-0.375, 0.0)));
    result = min(result, DrawN(place - float2(0.095, 0.0)));
    result = min(result, DrawT(place - float2(0.565, 0.0)));
    result = min(result, DrawR(place - float2(1.035, 0.0)));

    return min(result, DrawY(place - float2(1.505, 0.0)));
}

// --- The tape --------------------------------------------------------------------------------------------------------

// For the red stripes. They are as wide as the white ones, and the words stand in the middle of a white one: then the plate
// ends exactly where a red stripe would.
float CalculateDistanceToStripes(float place)
{
    const float distanceToMiddle = abs(frac(place / StripeDistance) - 0.5) * StripeDistance;

    return distanceToMiddle - StripeDistance * 0.25;
}

// How much of the pixel is inside: all of it half a pixel inside of the edge, nothing half a pixel outside.
float CalculateCoverage(float edgeDistance)
{
    const float pixelSize = max(length(float2(ddx(edgeDistance), ddy(edgeDistance))), 1e-5);

    return saturate(0.5 - edgeDistance / pixelSize);
}

// How much of the pixel is not hidden by the scene. The scene may be smaller than the picture. So the tape is compared with
// the four nearest pixels of its depth, and the results are mixed: otherwise large steps would be seen where a thing covers
// it.
float CalculateVisibility(float4 position)
{
    if (Constants.depthTexture == TapeConstants::NoDepth)
        return 1.0;

    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];
    float2 size;
    depthTexture.GetDimensions(size.x, size.y);

    // The middle of a pixel lies at 0.5. The scene was moved by the jitter, so the place moves with it.
    const float2 place = position.xy * Constants.depthScale + Constants.depthJitter - 0.5;
    const float2 corner = floor(place);
    const float2 way = place - corner;

    // Depth is reversed: the nearer thing has the larger one. The order is: lower left, lower right, upper right, upper left.
    const float4 depths = depthTexture.GatherRed(PictureSampler, (corner + 1.0) / size);
    const float4 isVisible = step(depths, position.z);

    return lerp(lerp(isVisible.w, isVisible.z, way.x), lerp(isVisible.x, isVisible.y, way.x), way.y);
}

PixelOutput PixelMain(PixelInput input)
{
    // How far the pixel is on the way from one cut to the other.
    const TapePiece piece = Pieces[input.index];
    const float height = input.place.y;
    const float distanceBetweenCuts = length(piece.end - piece.start) + height * (piece.endSkew - piece.startSkew);
    const float way = (input.place.x - height * piece.startSkew) / distanceBetweenCuts;
    const float2 place = float2(lerp(piece.startPlace, piece.endPlace, way), height);

    // The words stand on a plate in the middle of the pattern.
    static const float HalfPlate = StripeDistance * 3.75;
    const float patternMiddle = (floor(place.x / PatternLength) + 0.5) * PatternLength;
    const float2 placeOnPlate = float2(place.x - patternMiddle, height);
    const float2 placeOnWords = piece.areWordsTurned > 0.5 ? -placeOnPlate : placeOnPlate;

    // A whole word has the same opacity, so it depends on the middle of the plate.
    static const float FadeLength = 0.8;
    const float distanceToTurn = abs(patternMiddle - piece.turnPlace);
    const float wordsOpacity = smoothstep(HalfPlate, HalfPlate + FadeLength, distanceToTurn);

    const float tape = CalculateCoverage(abs(height) - piece.halfWidth);
    const float stripes = CalculateCoverage(CalculateDistanceToStripes(place.x));
    const float plate = CalculateCoverage(abs(placeOnPlate.x) - HalfPlate);
    // Where the pattern starts anew, the distance to the words jumps. The plate does not reach there.
    const float words = CalculateCoverage(CalculateDistanceToWords(placeOnWords)) * plate * wordsOpacity;

    const float3 color = lerp(White, Red, max(stripes, plate) * (1.0 - words));

    PixelOutput output;
    const float opacity = Opacity * saturate(lerp(piece.startOpacity, piece.endOpacity, way));
    output.color = float4(color, opacity * tape * CalculateVisibility(input.position));

    return output;
}
