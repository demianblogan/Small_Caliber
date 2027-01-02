#pragma once

#include "Gameplay/Level.h"

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // A level as JSON, short enough to be written by hand: every thing has a line of its own, and what is as usual (no
    // rotation, the ordinary size) is left out. The painted ground and
    // the texts are not in it.
    [[nodiscard]] std::string ConvertToJSON(const Level& level);

    // Unlike the settings, a level with a mistake is not loaded at all: a tree that silently disappears would be found much
    // later. Returns a message with the line of the first mistake.
    [[nodiscard]] std::expected<Level, std::string> ParseLevel(std::string_view JSONText);

    // Where the painted ground of a level lies: LevelGround.png beside Level.json. A level without such a picture has no
    // painted ground.
    [[nodiscard]] std::filesystem::path GetPaintedGroundPath(const std::filesystem::path& levelPath);

    // All files of the level. Its texts are only read and never written. The messages contain the path.
    [[nodiscard]] std::expected<Level, std::string> LoadLevel(const std::filesystem::path& path);
    [[nodiscard]] std::expected<void, std::string> SaveLevel(const std::filesystem::path& path, const Level& level);

    // Only the picture beside the level. Without painted ground it is removed.
    [[nodiscard]] std::expected<void, std::string> SavePaintedGround(const std::filesystem::path& levelPath,
                                                                     const World::PaintedGround& paintedGround);
}
