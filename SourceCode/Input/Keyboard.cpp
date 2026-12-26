#include "Input/Keyboard.h"

#include <utility>

namespace SmallCaliber::Input
{
    void Keyboard::PressKey(Key key)
    {
        m_heldKeys.set(std::to_underlying(key));
    }

    void Keyboard::ReleaseKey(Key key)
    {
        m_heldKeys.reset(std::to_underlying(key));
    }

    void Keyboard::ReleaseAll() noexcept
    {
        m_heldKeys.reset();
    }

    bool Keyboard::IsKeyHeld(Key key) const
    {
        return m_heldKeys.test(std::to_underlying(key));
    }

    bool Keyboard::IsAnyKeyHeld() const noexcept
    {
        return m_heldKeys.any();
    }
}
