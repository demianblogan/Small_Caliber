#pragma once

#include <memory>
#include <vector>

// Only declared, so that code which includes this header does not see SDL.
struct SDL_Gamepad;
union SDL_Event;

namespace SmallCaliber::Input
{
    struct Gamepad;
}

namespace SmallCaliber::Platform
{
    // All gamepads that are connected to the computer. They may come and go at any time. SDLLibrary must exist.
    class Gamepads
    {
    public:
        // Notices gamepads that are connected or removed. SDL also reports those that were there before the game started.
        void ProcessEvent(const SDL_Event& event);

        // Writes the state of the gamepad that is used: the first one, until a button is pressed on another.
        void Read(Input::Gamepad& state);

    private:
        struct Deleter
        {
            void operator()(SDL_Gamepad* gamepad) const noexcept;
        };

        std::vector<std::unique_ptr<SDL_Gamepad, Deleter>> m_gamepads; // The one that is used is the first
    };
}
