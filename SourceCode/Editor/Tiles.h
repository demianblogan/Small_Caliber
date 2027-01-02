#pragma once

#include <glm/vec2.hpp>

#include <cstdint>
#include <span>
#include <string>

namespace SmallCaliber::Editor
{
    // A part of a picture on the video card, from (0, 0) at its upper left corner to (1, 1). See
    // RenderSystem::AddInterfacePicture().
    struct TilePicture
    {
        std::uint64_t texture = 0; // 0: the tile has only its name
        glm::vec2 start{0.0f};
        glm::vec2 end{1.0f};
    };

    struct Tile
    {
        std::string name;
        TilePicture picture;
        bool isChosen = false;
    };

    // How many rows they need where so many pixels are free.
    [[nodiscard]] int CountTileRows(std::span<const Tile> tiles, float width);

    // Of so many rows, with the room between them, in pixels.
    [[nodiscard]] float CalculateTilesHeight(int rowCount);

    // Large buttons with a picture and the name below it, side by side in the window that is open. Returns the number of the
    // one that was pressed, or -1.
    [[nodiscard]] int DrawTiles(std::span<const Tile> tiles);
}
