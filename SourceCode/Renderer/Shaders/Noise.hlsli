// Random lumps in space, for everything that has no texture.

// A number from 0 to 1 that looks random but is always the same for the same corner.
float CalculateRandomNumber(int3 corner)
{
    uint hash = uint(corner.x) * 374761393u + uint(corner.y) * 668265263u + uint(corner.z) * 2147483647u;
    hash = (hash ^ (hash >> 13)) * 1274126177u;
    hash ^= hash >> 16;

    return float(hash & 0xFFFFu) / 65535.0;
}

// Soft lumps from 0 to 1, one for every unit.
float CalculateLumps(float3 place)
{
    const int3 corner = int3(floor(place));
    const float3 way = frac(place);
    const float3 share = way * way * (3.0 - 2.0 * way);

    float layers[2];
    for (int layer = 0; layer < 2; ++layer)
    {
        const float near = lerp(CalculateRandomNumber(corner + int3(0, 0, layer)),
                                CalculateRandomNumber(corner + int3(1, 0, layer)), share.x);
        const float far = lerp(CalculateRandomNumber(corner + int3(0, 1, layer)),
                               CalculateRandomNumber(corner + int3(1, 1, layer)), share.x);
        layers[layer] = lerp(near, far, share.y);
    }

    return lerp(layers[0], layers[1], share.z);
}
