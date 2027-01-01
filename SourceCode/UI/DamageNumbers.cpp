#include "UI/DamageNumbers.h"

#include "UI/ScreenShapes.h"

#include <glm/vec2.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>

namespace SmallCaliber::UI
{
    void DrawDamageNumbers(std::span<const Gameplay::HitSign> signs, double time, const Renderer::Camera& camera,
                           float aspectRatio, ImFont* font)
    {
        using namespace Screen;

        constexpr glm::vec2 Start(56.0f, -62.0f); // From the enemy, beside the cross at the aim
        constexpr float RiseWay = 34.0f;
        constexpr float Height = 32.0f;
        constexpr glm::vec3 LastHitColor = FromBytes(255, 90, 60);

        // In seconds.
        constexpr float Life = 0.95f;
        constexpr float RiseTime = 0.5f;
        constexpr float FadingTime = 0.2f;

        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        for (const Gameplay::HitSign& sign : signs)
        {
            const float age = static_cast<float>(std::max(time - sign.time, 0.0));
            const std::optional<glm::vec2> place = FindPlace(camera, aspectRatio, sign.place);
            if (age >= Life || !place.has_value())
                continue;

            const View view{.origin = *place, .scale = CalculateScale()};
            const float rise = 1.0f - std::pow(1.0f - std::min(age / RiseTime, 1.0f), 3.0f);
            WriteNumber(list, view, Start - glm::vec2(0.0f, RiseWay * rise),
                        std::format("\u2212{}", static_cast<int>(std::ceil(sign.lostHealth))), Height,
                        NumberLook{.color = sign.isDestroyed ? LastHitColor : White,
                                   .edgeColor = Black,
                                   .opacity = std::min((Life - age) / FadingTime, 1.0f)},
                        font);
        }
    }
}
