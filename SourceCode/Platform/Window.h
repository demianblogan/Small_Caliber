#pragma once

#include <expected>
#include <memory>
#include <string>

// Only declared, so that code which includes this header does not see SDL.
struct SDL_Window;
union SDL_Event;

namespace SmallCaliber::Input
{
    struct InputDevices;
}

namespace SmallCaliber::Platform
{
    struct WindowSize
    {
        int width = 0;
        int height = 0;

        bool operator==(const WindowSize&) const = default;
    };

    // The window of the game. It opens in full screen; Alt+Enter switches to an ordinary window and back.
    // Full screen is a window without a border over the whole screen: the video mode of the monitor does not change, and
    // switching to another program (or to the debugger) is instant.
    class Window
    {
    public:
        // SDLLibrary must exist.
        [[nodiscard]] static std::expected<Window, std::string> Create(const std::string& title);

        // Handles everything that has happened to the window since the last call and passes the keyboard and the mouse on
        // to the devices. While the window is minimized there is nothing to show, so this function waits until something
        // happens, and the game uses no processor time. Platform::DebugInterface must exist.
        void ProcessEvents(Input::InputDevices& devices);

        // The player has asked to close the game: the close button or Alt+F4.
        [[nodiscard]] bool IsCloseRequested() const noexcept;

        // The size of the picture in real pixels, whatever scale is set in Windows.
        [[nodiscard]] WindowSize GetSizeInPixels() const noexcept;

        // The window as Windows knows it (HWND), for the renderer.
        [[nodiscard]] void* GetNativeHandle() const;

        // The window as SDL knows it, for the other classes of this module.
        [[nodiscard]] SDL_Window* GetSDLWindow() const noexcept;

    private:
        struct Deleter
        {
            void operator()(SDL_Window* window) const noexcept;
        };

        explicit Window(SDL_Window* window);

        void ProcessEvent(const SDL_Event& event, Input::InputDevices& devices);
        void ToggleFullscreen();

        std::unique_ptr<SDL_Window, Deleter> m_window;
        WindowSize m_sizeInPixels;
        bool m_isMinimized = false;
        bool m_isCloseRequested = false;
    };
}
