#include "Input/Gamepad.h"
#include "Platform/Gamepads.h"

#include <SDL3/SDL.h>
#include <gtest/gtest.h>

namespace SmallCaliber::Platform
{
    // SDL can pretend that a gamepad is connected. A real one may be there as well, but nobody touches it.
    class GamepadsTests : public testing::Test
    {
    protected:
        void SetUp() override
        {
            ASSERT_TRUE(SDL_Init(SDL_INIT_GAMEPAD)) << SDL_GetError();
        }

        void TearDown() override
        {
            m_gamepads = Gamepads{}; // Closed before SDL ends
            SDL_Quit();
        }

        static SDL_JoystickID Connect()
        {
            SDL_VirtualJoystickDesc description;
            SDL_INIT_INTERFACE(&description);
            description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
            description.naxes = SDL_GAMEPAD_AXIS_COUNT;
            description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
            description.name = "Test";

            return SDL_AttachVirtualJoystick(&description);
        }

        Input::Gamepad Read()
        {
            SDL_Event event;
            while (SDL_PollEvent(&event))
                m_gamepads.ProcessEvent(event);

            Input::Gamepad state;
            m_gamepads.Read(state);

            return state;
        }

        Gamepads m_gamepads;
    };

    TEST_F(GamepadsTests, GamepadThatIsUsedIsRead)
    {
        const SDL_JoystickID id = Connect();
        ASSERT_NE(id, 0u) << SDL_GetError();
        EXPECT_TRUE(Read().isConnected);

        SDL_Joystick* joystick = SDL_GetJoystickFromID(id);
        ASSERT_NE(joystick, nullptr);

        // Up and to the right, with the right trigger pressed. Y of SDL points down.
        SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MAX);
        SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHTY, SDL_JOYSTICK_AXIS_MIN);
        SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_JOYSTICK_AXIS_MIN);
        SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, SDL_JOYSTICK_AXIS_MAX);
        const Input::Gamepad state = Read();

        EXPECT_NEAR(state.leftStick.x, 1.0f, 0.01f);
        EXPECT_NEAR(state.rightStick.y, 1.0f, 0.01f);
        EXPECT_TRUE(state.IsButtonHeld(Input::GamepadButton::RightTrigger));
        EXPECT_FALSE(state.IsButtonHeld(Input::GamepadButton::LeftTrigger));

        EXPECT_TRUE(SDL_DetachVirtualJoystick(id));
        EXPECT_FALSE(Read().IsButtonHeld(Input::GamepadButton::RightTrigger));
    }
}
