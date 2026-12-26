#include "Gameplay/AimMarks.h"

#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // TODO(UI): the player chooses the shape, the size, the color and the line in the settings.
        constexpr glm::vec3 AimColor(1.0f);
        constexpr float AimRadius = 1.1f; // In meters, like everything here
        constexpr float LineWidth = 0.085f;

        constexpr glm::vec3 EdgeColor(0.0f);
        constexpr float EdgeOpacity = 0.7f;

        // Called twice: for the dark edge, which makes every part larger, and for the color.
        void AddCross(const glm::vec3& point, const glm::vec4& color, float edgeWidth, std::vector<Renderer::Mark>& marks)
        {
            constexpr float LineStart = AimRadius * 0.42f;
            constexpr float DotRadius = AimRadius * 0.1f;
            constexpr std::array Directions{glm::vec3(1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -1.0f),
                                            glm::vec3(-1.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f)};

            for (const glm::vec3& direction : Directions)
                marks.push_back(Renderer::Mark{
                    .position = point + direction * ((LineStart + AimRadius) * 0.5f),
                    .right = glm::vec3(-direction.z, 0.0f, direction.x),
                    .halfWidth = LineWidth * 0.5f + edgeWidth,
                    .up = direction,
                    .halfHeight = (AimRadius - LineStart + LineWidth) * 0.5f + edgeWidth,
                    .color = color,
                });

            // A line as wide as the radius fills the ring.
            const float radius = DotRadius + edgeWidth;
            marks.push_back(Renderer::Mark{
                .position = point, .ringWidth = radius, .halfWidth = radius, .halfHeight = radius, .color = color});
        }

        void AddDottedLine(const BarrelView& barrel, float end, std::vector<Renderer::Mark>& marks)
        {
            constexpr float DashLength = 0.4f;
            constexpr float DashDistance = 0.9f; // From the start of a dash to the start of the next one
            constexpr float DashWidth = LineWidth * 0.8f;
            constexpr float EdgeWidth = LineWidth * 0.45f;
            constexpr float Opacity = 0.8f;

            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const glm::vec3 forward(-std::sin(barrel.heading), 0.0f, -std::cos(barrel.heading));
            const glm::vec3 right(-forward.z, 0.0f, forward.x);

            for (float start = barrel.muzzleDistance + DashLength; start < end; start += DashDistance)
            {
                const float length = std::min(DashLength, end - start);
                Renderer::Mark dash{
                    .position = barrel.position + forward * (start + length * 0.5f),
                    .right = right,
                    .halfWidth = DashWidth * 0.5f + EdgeWidth,
                    .up = forward,
                    .halfHeight = length * 0.5f,
                    .color = glm::vec4(EdgeColor, EdgeOpacity * Opacity),
                };
                marks.push_back(dash);

                dash.halfWidth = DashWidth * 0.5f;
                dash.color = glm::vec4(AimColor, Opacity);
                marks.push_back(dash);
            }
        }
    }

    void AddAimMarks(const glm::vec3& aimPoint, const BarrelView& barrel, std::vector<Renderer::Mark>& marks)
    {
        // The line stops before the cross and does not cover it.
        constexpr float DistanceToAim = AimRadius * 1.05f;
        AddDottedLine(barrel, glm::distance(aimPoint, barrel.position) - DistanceToAim, marks);

        // First the dark edge of the whole cross, so that no part of it lies over the color.
        constexpr float EdgeWidth = LineWidth * 0.55f;
        AddCross(aimPoint, glm::vec4(EdgeColor, EdgeOpacity), EdgeWidth, marks);
        AddCross(aimPoint, glm::vec4(AimColor, 1.0f), 0.0f, marks);
    }
}
