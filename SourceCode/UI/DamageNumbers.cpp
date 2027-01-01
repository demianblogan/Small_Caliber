#include "UI/DamageNumbers.h"

#include "UI/ScreenShapes.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>
#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>

namespace SmallCaliber::UI
{
    void DrawDamageNumbers(std::span<const Gameplay::HitSign> signs, double time, const Renderer::Camera& camera,
                           float aspectRatio, ImFont* font)
    {
        using namespace Screen;

        constexpr glm::vec2 ScreenSize(1920.0f, 1080.0f);
        constexpr glm::vec2 Start(56.0f, -62.0f); // From the enemy, beside the cross at the aim
        constexpr float RiseWay = 34.0f;
        constexpr float Height = 32.0f;
        constexpr glm::vec3 LastHitColor = FromBytes(255, 90, 60);

        // In seconds.
        constexpr float Life = 0.95f;
        constexpr float RiseTime = 0.5f;
        constexpr float FadingTime = 0.2f;

        ImDrawList& list = *ImGui::GetBackgroundDrawList();
        const glm::vec2 screen(ImGui::GetIO().DisplaySize.x, ImGui::GetIO().DisplaySize.y);
        const float scale = std::min(screen.x / ScreenSize.x, screen.y / ScreenSize.y);
        const glm::mat4 toPicture = Renderer::CalculateViewProjection(camera, aspectRatio);
        for (const Gameplay::HitSign& sign : signs)
        {
            const float age = static_cast<float>(std::max(time - sign.time, 0.0));
            const glm::vec4 place = toPicture * glm::vec4(sign.place, 1.0f);
            if (age >= Life || place.w <= camera.nearDistance)
                continue;

            const glm::vec2 share(place.x / place.w, -place.y / place.w);
            const View view{.origin = (share * 0.5f + 0.5f) * screen, .scale = scale};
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
