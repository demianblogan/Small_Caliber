#include "Input/PressDetector.h"

#include <utility>

namespace SmallCaliber::Input
{
    bool PressDetector::Update(bool isHeld) noexcept
    {
        const bool wasHeld = std::exchange(m_wasHeld, isHeld);

        return isHeld && !wasHeld;
    }
}
