// For small things that are flat squares and always face the camera. Lighting.hlsli must be included before.

static const uint ParticleVertexCount = 6;

// The corners of a square, from -1 to 1. Two triangles without a vertex buffer: the number of a vertex tells the corner.
float2 GetParticleCorner(uint vertex)
{
    static const float2 Corners[ParticleVertexCount] = {float2(-1.0, -1.0), float2(1.0, -1.0), float2(1.0, 1.0),
                                                        float2(-1.0, -1.0), float2(1.0, 1.0),  float2(-1.0, 1.0)};

    return Corners[vertex];
}

// The directions of the picture in the world. The rows of the matrix of the camera point there.
float3 GetPictureRight()
{
    return normalize(Camera.viewProjection[0].xyz);
}

float3 GetPictureUp()
{
    return normalize(Camera.viewProjection[1].xyz);
}

float3 GetDirectionToCamera()
{
    return cross(GetPictureRight(), GetPictureUp());
}

// From a direction in the picture, with Z towards the camera, to one in the world.
float3 ConvertToWorld(float3 direction)
{
    return GetPictureRight() * direction.x + GetPictureUp() * direction.y + GetDirectionToCamera() * direction.z;
}

// Things so small need no fine shadow: a few points of the map are enough.
float CalculateParticleSunVisibility(float3 worldPosition)
{
    return CalculateSunVisibility(worldPosition, float3(0.0, 1.0, 0.0), 0.0, 4, 6) * ReadCloudVisibility(worldPosition);
}

// A number from 0 to 1 that looks random but is always the same for the same corner.
float CalculateRandomNumber(int2 corner)
{
    uint hash = uint(corner.x) * 374761393u + uint(corner.y) * 668265263u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;

    return float(hash & 0xFFFFu) / 65535.0;
}

// Soft random hills from 0 to 1, one for every unit. X is the height, Y and Z say how steep it grows along both axes.
float3 CalculateHills(float2 place)
{
    const int2 corner = int2(floor(place));
    const float2 way = frac(place);
    const float2 share = way * way * (3.0 - 2.0 * way);
    const float2 growth = 6.0 * way * (1.0 - way);

    const float a = CalculateRandomNumber(corner);
    const float b = CalculateRandomNumber(corner + int2(1, 0));
    const float c = CalculateRandomNumber(corner + int2(0, 1));
    const float d = CalculateRandomNumber(corner + int2(1, 1));

    return float3(lerp(lerp(a, b, share.x), lerp(c, d, share.x), share.y), lerp(b - a, d - c, share.y) * growth.x,
                  lerp(c - a, d - b, share.x) * growth.y);
}
