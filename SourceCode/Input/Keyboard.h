#pragma once

#include "Input/Key.h"

#include <bitset>

namespace SmallCaliber::Input
{
    // Remembers which keys are held.
    class Keyboard
    {
    public:
        void PressKey(Key key);
        void ReleaseKey(Key key);
        void ReleaseAll() noexcept;

        [[nodiscard]] bool IsKeyHeld(Key key) const;
        [[nodiscard]] bool IsAnyKeyHeld() const noexcept;

    private:
        std::bitset<KeyCount> m_heldKeys;
    };
}
