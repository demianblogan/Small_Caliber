// The net of heights on the water, for the shader that lets the waves run and for the one that draws them.

// The same numbers are in WaterSurface.cpp.
static const int2 WaterCellCount = int2(832, 512);
static const float WaterCellSize = 0.08; // In meters

// The net wanders over the level, but a cell of the world always stays at the same place of the texture, which so repeats
// itself.
int2 FindWaterTexel(int2 cell)
{
    const int2 rest = cell % WaterCellCount;

    return rest + WaterCellCount * int2(rest < 0);
}
