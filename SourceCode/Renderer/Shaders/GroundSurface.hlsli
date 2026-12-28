// Where the surface of the ground is, for the shaders that draw it.

#include "GroundShape.hlsli"

SamplerState MapSampler : register(s2); // Goes on with the edge behind it

// The same struct is in GroundPieces.h.
struct GroundPiece
{
    float2 lowest;
    float2 highest;
    uint cellsPerSide;
};

StructuredBuffer<GroundPiece> GroundPieces : register(t0);

// Without a vertex buffer: the number of a vertex tells to which cell of the piece it belongs, and which corner of the two
// triangles it is.
float3 GetGroundVertex(uint vertex, uint pieceIndex)
{
    static const uint2 Corners[6] = {uint2(0, 1), uint2(1, 1), uint2(1, 0), uint2(0, 1), uint2(1, 0), uint2(0, 0)};

    const GroundPiece piece = GroundPieces[pieceIndex];
    const uint cell = vertex / 6;
    const uint2 corner = uint2(cell % piece.cellsPerSide, cell / piece.cellsPerSide) + Corners[vertex % 6];
    const float2 place = lerp(piece.lowest, piece.highest, float2(corner) / piece.cellsPerSide);

    // Large pieces are flat.
    return float3(place.x, piece.cellsPerSide > 1 ? -ReadGroundDepth(MapSampler, place) : 0.0, place.y);
}
