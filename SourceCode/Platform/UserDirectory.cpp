#include "Platform/UserDirectory.h"

#include <SDL3/SDL.h>

#include <memory>
#include <string_view>

namespace SmallCaliber::Platform
{
    std::filesystem::path GetUserDirectory()
    {
        // The names must never change: the players would lose their files.
        const std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath("Alone Bull", "Small Caliber"), &SDL_free);
        if (path == nullptr)
            return {};

        // SDL gives UTF-8. A path takes char as the code page of Windows, and only char8_t as UTF-8.
        const std::string_view text(path.get());

        return std::filesystem::path(std::u8string(text.begin(), text.end()));
    }
}
