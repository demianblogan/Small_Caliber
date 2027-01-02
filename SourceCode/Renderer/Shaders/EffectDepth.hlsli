// For fire and smoke, which are drawn into a smaller picture than the scene: that picture has no depth of its own.

// The same struct is in ShaderConstants.h.
struct GlowConstants
{
    static const uint NoDepth = 0xFFFFFFFF;

    // From pixels of the target to pixels of the depth texture.
    float2 depthScale;

    // A place in the descriptor heap, or NoDepth where the video card compares the depth.
    uint depthTexture;

    // A place in the descriptor heap. Only for the flames, see FlameNoise.h.
    uint noiseTexture;
};

ConstantBuffer<GlowConstants> Constants : register(b0);

// Whether something in the scene is in front of this depth. Depth is reversed: nearer means greater.
bool IsHidden(float2 pixel, float depth)
{
    if (Constants.depthTexture == GlowConstants::NoDepth)
        return false;

    const Texture2D<float> depthTexture = ResourceDescriptorHeap[Constants.depthTexture];

    return depthTexture.Load(int3(pixel * Constants.depthScale, 0)) > depth;
}
