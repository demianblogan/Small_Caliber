#pragma once

#include "Renderer/TextureData.h"

namespace SmallCaliber::Renderer
{
    // Random numbers for the lumps of the flames. Green is the red of another place: with both of them the shader gets two
    // layers of a noise in space out of a flat picture at once.
    [[nodiscard]] TextureData CreateFlameNoise();
}
