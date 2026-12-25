#pragma once

namespace SmallCaliber::Input
{
    // Finds the moment when a button goes down. For actions that happen once per press, however long it is held.
    class PressDetector
    {
    public:
        // Called once per frame. Returns true only in the frame in which the button has been pressed.
        [[nodiscard]] bool Update(bool isHeld) noexcept;

    private:
        bool m_wasHeld = false;
    };
}
