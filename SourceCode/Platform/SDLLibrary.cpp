#include "Platform/SDLLibrary.h"

#include "Core/Logging/Log.h"

#include <SDL3/SDL.h>

#include <format>
#include <utility>

namespace SmallCaliber::Platform
{
    using namespace Core;

    std::expected<SDLLibrary, std::string> SDLLibrary::Create()
    {
        // Video is the part of SDL that makes windows. It starts the events as well.
        if (!SDL_Init(SDL_INIT_VIDEO))
            return std::unexpected(std::format("SDL could not start: {}", SDL_GetError()));

        // The game can be played without gamepads.
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
            Log::Write(LogCategory::Platform, LogLevel::Warning, "Gamepads cannot be used: {}", SDL_GetError());

        const int version = SDL_GetVersion();
        Log::Write(LogCategory::Platform, LogLevel::Info, "SDL {}.{}.{}", SDL_VERSIONNUM_MAJOR(version),
                   SDL_VERSIONNUM_MINOR(version), SDL_VERSIONNUM_MICRO(version));

        return SDLLibrary();
    }

    SDLLibrary::SDLLibrary(SDLLibrary&& other) noexcept
        : m_isRunning(std::exchange(other.m_isRunning, false))
    {}

    SDLLibrary& SDLLibrary::operator=(SDLLibrary&& other) noexcept
    {
        // The other object takes over what this one had and stops it, if needed, in its destructor.
        std::swap(m_isRunning, other.m_isRunning);

        return *this;
    }

    SDLLibrary::~SDLLibrary()
    {
        if (m_isRunning)
            SDL_Quit();
    }
}
