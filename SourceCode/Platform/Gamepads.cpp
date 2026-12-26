#include "Platform/Gamepads.h"

#include "Core/Logging/Log.h"
#include "Input/Gamepad.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <utility>

namespace SmallCaliber::Platform
{
    using namespace Core;

    // SDL has no names for these numbers, so the game may use them for the triggers.
    static_assert(SDL_GAMEPAD_BUTTON_COUNT <= std::to_underlying(Input::GamepadButton::LeftTrigger));

    namespace
    {
        // From -1 to 1. The numbers of SDL reach one step farther to the negative side.
        float ReadAxis(SDL_Gamepad* gamepad, SDL_GamepadAxis axis)
        {
            return std::max(static_cast<float>(SDL_GetGamepadAxis(gamepad, axis)) / SDL_JOYSTICK_AXIS_MAX, -1.0f);
        }

        // Y of SDL points down.
        glm::vec2 ReadStick(SDL_Gamepad* gamepad, SDL_GamepadAxis horizontal, SDL_GamepadAxis vertical)
        {
            return glm::vec2(ReadAxis(gamepad, horizontal), -ReadAxis(gamepad, vertical));
        }

        std::bitset<Input::GamepadButtonCount> ReadButtons(SDL_Gamepad* gamepad)
        {
            constexpr float PressedTrigger = 0.3f; // A part of the full way

            std::bitset<Input::GamepadButtonCount> buttons;
            for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; ++button)
                buttons.set(static_cast<std::size_t>(button),
                            SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(button)));

            buttons.set(std::to_underlying(Input::GamepadButton::LeftTrigger),
                        ReadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > PressedTrigger);
            buttons.set(std::to_underlying(Input::GamepadButton::RightTrigger),
                        ReadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > PressedTrigger);

            return buttons;
        }
    }

    void Gamepads::Deleter::operator()(SDL_Gamepad* gamepad) const noexcept
    {
        SDL_CloseGamepad(gamepad);
    }

    void Gamepads::ProcessEvent(const SDL_Event& event)
    {
        if (event.type == SDL_EVENT_GAMEPAD_ADDED)
        {
            SDL_Gamepad* gamepad = SDL_OpenGamepad(event.gdevice.which);
            if (gamepad == nullptr)
            {
                Log::Write(LogCategory::Platform, LogLevel::Warning, "A gamepad cannot be used: {}", SDL_GetError());
                return;
            }

            const char* name = SDL_GetGamepadName(gamepad);
            Log::Write(LogCategory::Platform, LogLevel::Info, "Gamepad connected: {}", name != nullptr ? name : "no name");
            m_gamepads.emplace_back(gamepad);
        }
        else if (event.type == SDL_EVENT_GAMEPAD_REMOVED)
        {
            const auto isRemoved = [&event](const auto& gamepad)
            { return SDL_GetGamepadID(gamepad.get()) == event.gdevice.which; };
            if (std::erase_if(m_gamepads, isRemoved) > 0)
                Log::Write(LogCategory::Platform, LogLevel::Info, "Gamepad removed");
        }
    }

    void Gamepads::Read(Input::Gamepad& state)
    {
        state = Input::Gamepad{};
        if (m_gamepads.empty())
            return;

        // The first one goes first, so another takes over only while nothing is held on this one.
        const auto pressed =
            std::ranges::find_if(m_gamepads, [](const auto& gamepad) { return ReadButtons(gamepad.get()).any(); });
        if (pressed != m_gamepads.end())
            std::iter_swap(m_gamepads.begin(), pressed);

        SDL_Gamepad* gamepad = m_gamepads.front().get();
        state.isConnected = true;
        state.leftStick = ReadStick(gamepad, SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);
        state.rightStick = ReadStick(gamepad, SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY);
        state.heldButtons = ReadButtons(gamepad);
    }
}
