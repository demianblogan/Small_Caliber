#pragma once

#include <expected>
#include <string>

namespace SmallCaliber::Platform
{
    // SDL runs as long as this object exists. It must be created before the window and destroyed after it.
    class SDLLibrary
    {
    public:
        [[nodiscard]] static std::expected<SDLLibrary, std::string> Create();

        SDLLibrary(const SDLLibrary&) = delete;
        SDLLibrary& operator=(const SDLLibrary&) = delete;

        SDLLibrary(SDLLibrary&& other) noexcept;
        SDLLibrary& operator=(SDLLibrary&& other) noexcept;

        ~SDLLibrary();

    private:
        SDLLibrary() = default;

        bool m_isRunning = true;
    };
}
