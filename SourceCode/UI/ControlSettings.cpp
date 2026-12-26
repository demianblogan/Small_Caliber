#include "UI/ControlSettings.h"

namespace SmallCaliber::UI
{
    Input::DeadZones GetDeadZones(const ControlSettings& settings) noexcept
    {
        return Input::DeadZones{.left = static_cast<float>(settings.leftDeadZone) / 100.0f,
                                .right = static_cast<float>(settings.rightDeadZone) / 100.0f};
    }
}
