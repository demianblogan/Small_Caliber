#pragma once

#include "Platform/DisplayResolutions.h"
#include "Platform/ScreenMode.h"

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
    class Gamepads;

    // The window of the game. Without a border it covers the whole screen: the video mode of the monitor does not change,
    // and switching to another program (or to the debugger) is instant. Its size cannot be changed with the mouse.
    class Window
    {
    public:
        // SDLLibrary must exist. The size is the one of an ordinary window; if it does not fit the monitor, the default is
        // used.
        [[nodiscard]] static std::expected<Window, std::string> Create(const std::string& title, ScreenMode mode,
                                                                       WindowSize windowedSize);

        // Handles everything that has happened to the window since the last call and passes the keyboard, the mouse and the
        // gamepad on to the devices. While the window is minimized there is nothing to show, so this function waits until
        // something happens, and the game uses no processor time. Platform::DebugInterface must exist.
        void ProcessEvents(Input::InputDevices& devices, Gamepads& gamepads);

        // The player has asked to close the game: the close button or Alt+F4.
        [[nodiscard]] bool IsCloseRequested() const noexcept;

        // The player has pressed Alt+Enter since the last call: the game should switch between the screen modes.
        [[nodiscard]] bool TakeScreenModeToggle() noexcept;

        // Does nothing if this has been asked for already, so it can be called in every frame. The size is the one of an
        // ordinary window; without a border the window is always as large as the screen.
        void SetScreenMode(ScreenMode mode, WindowSize windowedSize);

        // Keeps the pointer of the mouse inside of the window while the window has the focus, so that a click at the edge does
        // not go to another program. Does nothing if this has been asked for already.
        void KeepPointerInside(bool isKept);

        // Input goes to this window and not to another program.
        [[nodiscard]] bool HasFocus() const;

        // What can be chosen on the monitor where the window is now.
        [[nodiscard]] const DisplayResolutions& GetDisplayResolutions() const noexcept;

        // The size of the inside of the window in real pixels, whatever scale is set in Windows.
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

        void ProcessEvent(const SDL_Event& event, Input::InputDevices& devices, Gamepads& gamepads);
        void ReadSize();
        void UpdateDisplayResolutions();

        std::unique_ptr<SDL_Window, Deleter> m_window;
        WindowSize m_sizeInPixels;
        ScreenMode m_screenMode = ScreenMode::Borderless;
        WindowSize m_windowedSize;
        DisplayResolutions m_displayResolutions;
        bool m_isPointerKept = false;
        bool m_isScreenModeToggled = false;
        bool m_isMinimized = false;
        bool m_isCloseRequested = false;
    };
}
