#pragma once

#include "Gameplay/Level.h"

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // A level as JSON, short enough to be written by hand: every thing has a line of its own, and what is as usual (no
    // rotation, the ordinary size) is left out.
    [[nodiscard]] std::string ConvertToJSON(const Level& level);

    // Unlike the settings, a level with a mistake is not loaded at all: a tree that silently disappears would be found much
    // later. Returns a message with the line of the first mistake.
    [[nodiscard]] std::expected<Level, std::string> ParseLevel(std::string_view JSONText);

    // The messages of both contain the path.
    [[nodiscard]] std::expected<Level, std::string> LoadLevel(const std::filesystem::path& path);
    [[nodiscard]] std::expected<void, std::string> SaveLevel(const std::filesystem::path& path, const Level& level);
}
