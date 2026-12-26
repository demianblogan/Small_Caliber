#include "Input/DeviceSelector.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Input
{
    // A gamepad is connected, but nothing is touched yet.
    class DeviceSelectorTests : public testing::Test
    {
    protected:
        DeviceSelectorTests()
        {
            m_devices.gamepad.isConnected = true;
        }

        Device Update()
        {
            m_selector.Update(m_devices, DeadZones{.left = 0.2f, .right = 0.3f});

            return m_selector.GetDevice();
        }

        InputDevices m_devices;

    private:
        DeviceSelector m_selector;
    };

    TEST_F(DeviceSelectorTests, WhatIsTouchedTakesOver)
    {
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);

        m_devices.gamepad.leftStick.x = 0.8f;
        EXPECT_EQ(Update(), Device::Gamepad);
        m_devices.gamepad.leftStick.x = 0.0f;
        EXPECT_EQ(Update(), Device::Gamepad);

        m_devices.mouse.MoveTo(glm::vec2(50.0f, 0.0f));
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);

        m_devices.gamepad.heldButtons.set(0);
        EXPECT_EQ(Update(), Device::Gamepad);
        m_devices.gamepad.heldButtons.reset();

        m_devices.keyboard.PressKey(Key::W);
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);
    }

    TEST_F(DeviceSelectorTests, SmallMovementsAreIgnored)
    {
        m_devices.gamepad.leftStick.x = 0.1f; // A stick that does not come back to the middle
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);

        m_devices.gamepad.leftStick.x = 1.0f;
        EXPECT_EQ(Update(), Device::Gamepad);
        m_devices.mouse.MoveTo(glm::vec2(4.0f, 0.0f));
        EXPECT_EQ(Update(), Device::Gamepad);

        // Slow, but it goes on.
        m_devices.mouse.MoveTo(glm::vec2(8.0f, 0.0f));
        EXPECT_EQ(Update(), Device::Gamepad);
        m_devices.mouse.MoveTo(glm::vec2(12.0f, 0.0f));
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);
    }

    TEST_F(DeviceSelectorTests, BothTogetherDoNotAlternate)
    {
        m_devices.gamepad.leftStick.x = 1.0f;
        m_devices.keyboard.PressKey(Key::W);

        EXPECT_EQ(Update(), Device::KeyboardAndMouse);
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);
    }

    TEST_F(DeviceSelectorTests, RemovedGamepadGivesTheControlBack)
    {
        m_devices.gamepad.leftStick.x = 1.0f;
        EXPECT_EQ(Update(), Device::Gamepad);

        m_devices.gamepad = Gamepad{};
        EXPECT_EQ(Update(), Device::KeyboardAndMouse);
    }
}
