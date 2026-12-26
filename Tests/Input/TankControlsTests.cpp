#include "Input/TankControls.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>

namespace SmallCaliber::Input
{
    namespace
    {
        constexpr glm::vec2 WindowSize(1280.0f, 720.0f);

        glm::vec2 ReadDirection(std::initializer_list<Key> heldKeys)
        {
            InputDevices devices;
            for (const Key key : heldKeys)
                devices.keyboard.PressKey(key);

            return ReadTankControls(devices, TankBindings{}, WindowSize).moveDirection;
        }
    }

    TEST(TankControls, KeysPointToSidesOfScreen)
    {
        EXPECT_EQ(ReadDirection({Key::W}), glm::vec2(0.0f, 1.0f));
        EXPECT_EQ(ReadDirection({Key::S}), glm::vec2(0.0f, -1.0f));
        EXPECT_EQ(ReadDirection({Key::A}), glm::vec2(-1.0f, 0.0f));
        EXPECT_EQ(ReadDirection({Key::D}), glm::vec2(1.0f, 0.0f));
    }

    TEST(TankControls, DiagonalIsNotFaster)
    {
        const glm::vec2 direction = ReadDirection({Key::W, Key::D});

        EXPECT_GT(direction.x, 0.0f);
        EXPECT_FLOAT_EQ(direction.x, direction.y);
        EXPECT_FLOAT_EQ(glm::length(direction), 1.0f);
    }

    TEST(TankControls, OppositeKeysCancelEachOther)
    {
        EXPECT_EQ(ReadDirection({}), glm::vec2(0.0f));
        EXPECT_EQ(ReadDirection({Key::W, Key::S}), glm::vec2(0.0f));
        EXPECT_EQ(ReadDirection({Key::W, Key::S, Key::A}), glm::vec2(-1.0f, 0.0f));
    }

    TEST(TankControls, MouseAimsAndFires)
    {
        InputDevices devices;
        devices.mouse.MoveTo(glm::vec2(640.0f, 360.0f));
        EXPECT_FALSE(ReadTankControls(devices, TankBindings{}, WindowSize).isFiring);

        devices.mouse.PressButton(MouseButton::Left);
        const TankControls controls = ReadTankControls(devices, TankBindings{}, WindowSize);

        EXPECT_TRUE(controls.isFiring);
        EXPECT_EQ(controls.aimPlace, glm::vec2(0.0f));
    }

    TEST(TankControls, AimIsAPlaceInThePicture)
    {
        const auto readAim = [](const glm::vec2& pixel)
        {
            InputDevices devices;
            devices.mouse.MoveTo(pixel);

            return ReadTankControls(devices, TankBindings{}, WindowSize).aimPlace;
        };

        EXPECT_EQ(readAim({0.0f, 0.0f}), glm::vec2(-1.0f, 1.0f));
        EXPECT_EQ(readAim({960.0f, 540.0f}), glm::vec2(0.5f, -0.5f));
        EXPECT_EQ(readAim({5000.0f, -300.0f}), glm::vec2(1.0f, 1.0f)); // Outside the window
    }

    TEST(TankControls, UsesChangedBindings)
    {
        TankBindings bindings;
        bindings.moveUp.primary = MouseButton::Right;
        bindings.fire.primary = Key::W;

        InputDevices devices;
        devices.keyboard.PressKey(Key::W);
        EXPECT_EQ(ReadTankControls(devices, bindings, WindowSize).moveDirection, glm::vec2(0.0f));
        EXPECT_TRUE(ReadTankControls(devices, bindings, WindowSize).isFiring);

        devices.mouse.PressButton(MouseButton::Right);
        EXPECT_EQ(ReadTankControls(devices, bindings, WindowSize).moveDirection, glm::vec2(0.0f, 1.0f));
    }

    TEST(TankControls, AlternativeButtonWorksLikePrimary)
    {
        TankBindings bindings;
        bindings.fire.alternative = MouseButton::Right;

        InputDevices devices;
        devices.mouse.PressButton(MouseButton::Right);
        EXPECT_TRUE(ReadTankControls(devices, bindings, WindowSize).isFiring);

        // Releasing one of two held buttons changes nothing.
        devices.mouse.PressButton(MouseButton::Left);
        devices.mouse.ReleaseButton(MouseButton::Right);
        EXPECT_TRUE(ReadTankControls(devices, bindings, WindowSize).isFiring);
    }

    TEST(TankControls, ActionWithoutButtonsDoesNothing)
    {
        TankBindings bindings;
        bindings.moveUp = Binding{};

        InputDevices devices;
        devices.keyboard.PressKey(Key::W);

        EXPECT_EQ(ReadTankControls(devices, bindings, WindowSize).moveDirection, glm::vec2(0.0f));
    }

    TEST(TankControls, SticksDriveAndAim)
    {
        InputDevices devices;
        devices.gamepad.leftStick = glm::vec2(0.0f, 0.6f);
        devices.gamepad.rightStick = glm::vec2(-1.0f, 0.0f);
        TankControls controls = ReadGamepadControls(devices, TankBindings{}, DeadZones{.left = 0.2f, .right = 0.3f});

        EXPECT_NEAR(controls.moveDirection.y, 0.5f, 1e-4f); // Slowly
        EXPECT_NEAR(controls.aimDirection.x, -1.0f, 1e-4f);
        EXPECT_FALSE(controls.aimPlace.has_value());
        EXPECT_FALSE(controls.isFiring);

        devices.gamepad.heldButtons.set(static_cast<std::size_t>(GamepadButton::RightTrigger));
        controls = ReadGamepadControls(devices, TankBindings{}, DeadZones{});
        EXPECT_TRUE(controls.isFiring);
    }
}
