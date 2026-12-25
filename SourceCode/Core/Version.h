#pragma once

#include <string_view>

namespace SmallCaliber::Core
{
    struct Version
    {
        int major = 0;
        int minor = 0;
        int patch = 0;

        bool operator==(const Version&) const = default;
    };

    // Version of the game, taken from project(... VERSION ...) in CMakeLists.txt.
    [[nodiscard]] Version GetGameVersion() noexcept;

    // The same version as text: "0.1.0", or "0.1.0-dev" while this version is being made.
    [[nodiscard]] std::string_view GetGameVersionString() noexcept;
}
