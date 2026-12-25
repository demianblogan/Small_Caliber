#include "Input/InputDevices.h"

#include <optional>
#include <variant>

namespace SmallCaliber::Input
{
    bool InputDevices::IsHeld(const Binding& binding) const
    {
        const auto isButtonHeld = [this](const std::optional<Button>& button)
        {
            if (!button.has_value())
                return false;

            // The button is on one of two devices, and each remembers its own.
            if (const Key* key = std::get_if<Key>(&*button); key != nullptr)
                return keyboard.IsKeyHeld(*key);

            return mouse.IsButtonHeld(std::get<MouseButton>(*button));
        };

        return isButtonHeld(binding.primary) || isButtonHeld(binding.alternative);
    }

    void InputDevices::ReleaseAll() noexcept
    {
        keyboard.ReleaseAll();
        mouse.ReleaseAll();
    }
}
