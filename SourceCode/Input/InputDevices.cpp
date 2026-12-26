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

            // Every device remembers its own buttons.
            if (const Key* key = std::get_if<Key>(&*button); key != nullptr)
                return keyboard.IsKeyHeld(*key);

            if (const MouseButton* mouseButton = std::get_if<MouseButton>(&*button); mouseButton != nullptr)
                return mouse.IsButtonHeld(*mouseButton);

            return gamepad.IsButtonHeld(std::get<GamepadButton>(*button));
        };

        return isButtonHeld(binding.primary) || isButtonHeld(binding.alternative);
    }

    void InputDevices::ReleaseAll() noexcept
    {
        keyboard.ReleaseAll();
        mouse.ReleaseAll();
        gamepad.Release();
    }
}
