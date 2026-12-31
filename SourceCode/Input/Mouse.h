#pragma once

#include <glm/vec2.hpp>

#include <bitset>
#include <cstddef>

namespace SmallCaliber::Input
{
    enum class MouseButton
    {
        Left,
        Right,
    };

    // Remembers where the cursor is, which buttons are held and how far the wheel has been turned.
    class Mouse
    {
    public:
        void MoveTo(glm::vec2 position) noexcept;
        void PressButton(MouseButton button);
        void ReleaseButton(MouseButton button);
        void ReleaseAll() noexcept;

        // In notches of the wheel, away from the hand is positive.
        void TurnWheel(float notches) noexcept;

        // How far the wheel has been turned since the last call.
        [[nodiscard]] float TakeWheelTurn() noexcept;

        // In pixels from the upper left corner of the window, Y points down.
        [[nodiscard]] glm::vec2 GetPosition() const noexcept;

        [[nodiscard]] bool IsButtonHeld(MouseButton button) const;
        [[nodiscard]] bool IsAnyButtonHeld() const noexcept;

    private:
        static constexpr std::size_t ButtonCount = 2;

        glm::vec2 m_position{0.0f};
        std::bitset<ButtonCount> m_heldButtons;
        float m_wheelTurn = 0.0f;
    };
}
