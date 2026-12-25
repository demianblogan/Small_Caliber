#include "Input/Mouse.h"

#include <gtest/gtest.h>

namespace SmallCaliber::Input
{
    TEST(Mouse, HoldsButtonUntilRelease)
    {
        Mouse mouse;
        mouse.PressButton(MouseButton::Left);
        EXPECT_TRUE(mouse.IsButtonHeld(MouseButton::Left));
        EXPECT_FALSE(mouse.IsButtonHeld(MouseButton::Right));

        mouse.ReleaseButton(MouseButton::Left);
        EXPECT_FALSE(mouse.IsButtonHeld(MouseButton::Left));
    }

    TEST(Mouse, ReleasingAllButtonsKeepsPosition)
    {
        Mouse mouse;
        mouse.MoveTo(glm::vec2(320.0f, 200.0f));
        mouse.PressButton(MouseButton::Right);

        mouse.ReleaseAll();

        EXPECT_FALSE(mouse.IsButtonHeld(MouseButton::Right));
        EXPECT_EQ(mouse.GetPosition(), glm::vec2(320.0f, 200.0f));
    }
}
