#include "Input/Keyboard.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Input
{
    TEST(Keyboard, HoldsKeyUntilRelease)
    {
        Keyboard keyboard;
        EXPECT_FALSE(keyboard.IsKeyHeld(Key::W));

        keyboard.PressKey(Key::W);
        EXPECT_TRUE(keyboard.IsKeyHeld(Key::W));
        EXPECT_FALSE(keyboard.IsKeyHeld(Key::S));

        keyboard.ReleaseKey(Key::W);
        EXPECT_FALSE(keyboard.IsKeyHeld(Key::W));
    }

    TEST(Keyboard, ReleasesAllKeys)
    {
        Keyboard keyboard;
        keyboard.PressKey(Key::W);
        keyboard.PressKey(Key::D);

        keyboard.ReleaseAll();

        EXPECT_FALSE(keyboard.IsKeyHeld(Key::W));
        EXPECT_FALSE(keyboard.IsKeyHeld(Key::D));
    }
}
