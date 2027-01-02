#pragma once

#include "Editor/Tiles.h"
#include "Renderer/RenderSystem.h"

#include <cstdint>

namespace SmallCaliber::Editor
{
    // Pictures of everything that is drawn on the ground itself, in the order of Assets/Editor/GroundPictures.png. They are
    // taken from the game by hand.
    enum class GroundPicture
    {
        PlainRoad,
        GrassyRoad,
        Brook,
        River,
        Meadow,
        Dirt,
        Sand,
        Stubble,
    };

    class GroundPictures
    {
    public:
        // Without the file the tiles have only their names, and a warning is written.
        [[nodiscard]] static GroundPictures Load(Renderer::RenderSystem& renderSystem);

        [[nodiscard]] TilePicture Find(GroundPicture picture) const noexcept;

    private:
        std::uint64_t m_texture = 0;
    };
}
