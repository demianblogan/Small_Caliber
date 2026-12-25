#include "Input/TankControls.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <initializer_list>

namespace SmallCaliber::Input
{
    namespace
    {
        glm::vec2 ReadDirection(std::initializer_list<Key> heldKeys)
        {
            InputDevices devices;
            for (const Key key : heldKeys)
                devices.keyboard.PressKey(key);

            return ReadTankControls(devices, TankBindings{}).moveDirection;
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
        EXPECT_FALSE(ReadTankControls(devices, TankBindings{}).isFiring);

        devices.mouse.PressButton(MouseButton::Left);
        const TankControls controls = ReadTankControls(devices, TankBindings{});

        EXPECT_TRUE(controls.isFiring);
        EXPECT_EQ(controls.aimPosition, glm::vec2(640.0f, 360.0f));
    }

    TEST(TankControls, UsesChangedBindings)
    {
        TankBindings bindings;
        bindings.moveUp.primary = MouseButton::Right;
        bindings.fire.primary = Key::W;

        InputDevices devices;
        devices.keyboard.PressKey(Key::W);
        EXPECT_EQ(ReadTankControls(devices, bindings).moveDirection, glm::vec2(0.0f));
        EXPECT_TRUE(ReadTankControls(devices, bindings).isFiring);

        devices.mouse.PressButton(MouseButton::Right);
        EXPECT_EQ(ReadTankControls(devices, bindings).moveDirection, glm::vec2(0.0f, 1.0f));
    }

    TEST(TankControls, AlternativeButtonWorksLikePrimary)
    {
        TankBindings bindings;
        bindings.fire.alternative = MouseButton::Right;

        InputDevices devices;
        devices.mouse.PressButton(MouseButton::Right);
        EXPECT_TRUE(ReadTankControls(devices, bindings).isFiring);

        // Releasing one of two held buttons changes nothing.
        devices.mouse.PressButton(MouseButton::Left);
        devices.mouse.ReleaseButton(MouseButton::Right);
        EXPECT_TRUE(ReadTankControls(devices, bindings).isFiring);
    }

    TEST(TankControls, ActionWithoutButtonsDoesNothing)
    {
        TankBindings bindings;
        bindings.moveUp = Binding{};

        InputDevices devices;
        devices.keyboard.PressKey(Key::W);

        EXPECT_EQ(ReadTankControls(devices, bindings).moveDirection, glm::vec2(0.0f));
    }
}
