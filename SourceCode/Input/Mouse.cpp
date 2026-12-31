#include "Input/Mouse.h"

#include <utility>

namespace SmallCaliber::Input
{
    void Mouse::MoveTo(glm::vec2 position) noexcept
    {
        m_position = position;
    }

    void Mouse::PressButton(MouseButton button)
    {
        m_heldButtons.set(std::to_underlying(button));
    }

    void Mouse::ReleaseButton(MouseButton button)
    {
        m_heldButtons.reset(std::to_underlying(button));
    }

    void Mouse::ReleaseAll() noexcept
    {
        m_heldButtons.reset();
        m_wheelTurn = 0.0f;
    }

    void Mouse::TurnWheel(float notches) noexcept
    {
        m_wheelTurn += notches;
    }

    float Mouse::TakeWheelTurn() noexcept
    {
        return std::exchange(m_wheelTurn, 0.0f);
    }

    glm::vec2 Mouse::GetPosition() const noexcept
    {
        return m_position;
    }

    bool Mouse::IsButtonHeld(MouseButton button) const
    {
        return m_heldButtons.test(std::to_underlying(button));
    }

    bool Mouse::IsAnyButtonHeld() const noexcept
    {
        return m_heldButtons.any();
    }
}
