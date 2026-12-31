#include "Gameplay/AimMarks.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <ranges>
#include <span>
#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Half of the height of the aim at a size of 100%. In meters, like everything here.
        constexpr float FullRadius = 1.1f;
        constexpr float LineWidth = 0.085f;

        constexpr glm::vec3 EdgeColor(0.0f);
        constexpr float EdgeOpacity = 0.7f;

        // --- Figures ---------------------------------------------------------------------------------------------------

        // Goes along one of the two axes. The aim reaches from -1 to 1, Y points up.
        struct Stroke
        {
            glm::vec2 from{0.0f};
            glm::vec2 to{0.0f};
        };

        struct Figure
        {
            std::span<const Stroke> strokes;
            float ringRadius = 0.0f; // 0 for no ring
            float dotRadius = 0.0f;
        };

        constexpr std::array CrossStrokes{
            Stroke{.from = {0.0f, 0.42f}, .to = {0.0f, 1.0f}},
            Stroke{.from = {0.0f, -1.0f}, .to = {0.0f, -0.42f}},
            Stroke{.from = {0.42f, 0.0f}, .to = {1.0f, 0.0f}},
            Stroke{.from = {-1.0f, 0.0f}, .to = {-0.42f, 0.0f}},
        };
        constexpr std::array SightStrokes{
            Stroke{.from = {0.0f, 0.42f}, .to = {0.0f, 1.05f}},
            Stroke{.from = {0.0f, -1.05f}, .to = {0.0f, -0.42f}},
            Stroke{.from = {0.42f, 0.0f}, .to = {1.05f, 0.0f}},
            Stroke{.from = {-1.05f, 0.0f}, .to = {-0.42f, 0.0f}},
        };
        constexpr std::array CornerStrokes{
            Stroke{.from = {-0.85f, 0.4f}, .to = {-0.85f, 0.85f}},   Stroke{.from = {-0.85f, 0.85f}, .to = {-0.4f, 0.85f}},
            Stroke{.from = {0.85f, 0.4f}, .to = {0.85f, 0.85f}},     Stroke{.from = {0.4f, 0.85f}, .to = {0.85f, 0.85f}},
            Stroke{.from = {-0.85f, -0.85f}, .to = {-0.85f, -0.4f}}, Stroke{.from = {-0.85f, -0.85f}, .to = {-0.4f, -0.85f}},
            Stroke{.from = {0.85f, -0.85f}, .to = {0.85f, -0.4f}},   Stroke{.from = {0.4f, -0.85f}, .to = {0.85f, -0.85f}},
        };

        // In the order of AimShape.
        constexpr std::array Figures{
            Figure{.strokes = CrossStrokes, .dotRadius = 0.1f},
            Figure{.ringRadius = 0.85f, .dotRadius = 0.12f},
            Figure{.strokes = SightStrokes, .ringRadius = 0.68f, .dotRadius = 0.09f},
            Figure{.strokes = CornerStrokes, .dotRadius = 0.12f},
        };
        static_assert(Figures.size() == AimShapeNames.size());

        // The plane the figure is drawn on.
        struct Sheet
        {
            glm::vec3 middle{0.0f};
            glm::vec3 right{1.0f, 0.0f, 0.0f};
            glm::vec3 up{0.0f, 0.0f, -1.0f};
        };

        Renderer::Mark CreateRing(const Sheet& sheet, float outerRadius, float width, const glm::vec4& color)
        {
            return Renderer::Mark{.position = sheet.middle,
                                  .ringWidth = width,
                                  .right = sheet.right,
                                  .halfWidth = outerRadius,
                                  .up = sheet.up,
                                  .halfHeight = outerRadius,
                                  .color = color};
        }

        // Called twice: for the dark edge, which makes every part larger, and for the color.
        void AddFigure(const Figure& figure, const Sheet& sheet, float radius, const glm::vec4& color, float edgeWidth,
                       std::vector<Renderer::Mark>& marks)
        {
            const float halfLineWidth = LineWidth * 0.5f + edgeWidth;
            for (const Stroke& stroke : figure.strokes)
            {
                // The ends reach half a line farther, so that two strokes meet in a sharp corner.
                const glm::vec2 middle = (stroke.from + stroke.to) * (0.5f * radius);
                const glm::vec2 halfSize = (stroke.to - stroke.from) * (0.5f * radius) + halfLineWidth;
                marks.push_back(Renderer::Mark{.position = sheet.middle + sheet.right * middle.x + sheet.up * middle.y,
                                               .right = sheet.right,
                                               .halfWidth = halfSize.x,
                                               .up = sheet.up,
                                               .halfHeight = halfSize.y,
                                               .color = color});
            }

            if (figure.ringRadius > 0.0f)
                marks.push_back(CreateRing(sheet, figure.ringRadius * radius + halfLineWidth, halfLineWidth * 2.0f, color));

            // A line as wide as the radius fills the ring.
            const float dotRadius = figure.dotRadius * radius + edgeWidth;
            marks.push_back(CreateRing(sheet, dotRadius, dotRadius, color));
        }

        // --- The line --------------------------------------------------------------------------------------------------

        struct LineStyle
        {
            float width = 0.0f;
            float edgeWidth = 0.0f;
            float opacity = 1.0f;
            float endOpacity = 1.0f; // At the far end, as a part of the opacity
        };

        // Where the line goes: from the end of the barrel to the height of the aim.
        struct LineWay
        {
            glm::vec3 start{0.0f};
            glm::vec3 forward{0.0f, 0.0f, -1.0f};
            float length = 0.0f; // Below 0 if the aim is at the barrel
        };

        LineWay FindLineWay(const BarrelView& barrel, const glm::vec3& aimPoint, float distanceToAim)
        {
            // The heading is 0 when the barrel points to -Z and grows counter-clockwise.
            const glm::vec3 direction(-std::sin(barrel.heading), 0.0f, -std::cos(barrel.heading));
            const glm::vec2 wayToAim(aimPoint.x - barrel.position.x, aimPoint.z - barrel.position.z);
            const float flatLength = glm::length(wayToAim) - barrel.muzzleDistance;
            const glm::vec3 start = barrel.position + direction * barrel.muzzleDistance;
            if (flatLength <= distanceToAim)
                return LineWay{.start = start, .forward = direction};

            const glm::vec3 way = direction * flatLength + glm::vec3(0.0f, aimPoint.y - barrel.position.y, 0.0f);

            return LineWay{.start = start, .forward = glm::normalize(way), .length = glm::length(way) - distanceToAim};
        }

        // A piece of the line between two distances from its start.
        void AddLinePiece(const LineWay& way, float start, float end, const LineStyle& style, const glm::vec3& color,
                          std::vector<Renderer::Mark>& marks)
        {
            Renderer::Mark piece{
                .position = way.start + way.forward * ((start + end) * 0.5f),
                .right = glm::normalize(glm::vec3(-way.forward.z, 0.0f, way.forward.x)),
                .halfWidth = style.width * 0.5f + style.edgeWidth,
                .up = way.forward,
                .halfHeight = (end - start) * 0.5f,
                .color = glm::vec4(EdgeColor, EdgeOpacity * style.opacity),
                .endOpacity = style.endOpacity,
            };
            marks.push_back(piece);

            piece.halfWidth = style.width * 0.5f;
            piece.color = glm::vec4(color, style.opacity);
            marks.push_back(piece);
        }

        void AddLine(BarrelLine line, const LineWay& way, const glm::vec3& color, std::vector<Renderer::Mark>& marks)
        {
            constexpr float DashLength = 0.4f;
            constexpr float DashDistance = 0.9f; // From the start of a dash to the start of the next one
            constexpr LineStyle Dotted{.width = LineWidth * 0.8f, .edgeWidth = LineWidth * 0.45f, .opacity = 0.8f};
            constexpr LineStyle Solid{.width = LineWidth, .edgeWidth = LineWidth * 0.35f, .opacity = 0.8f};
            constexpr LineStyle Fading{
                .width = LineWidth, .edgeWidth = LineWidth * 0.35f, .opacity = 0.9f, .endOpacity = 0.0f};

            const float end = way.length;
            if (end <= 0.0f)
                return;

            switch (line)
            {
                case BarrelLine::None:
                    break;
                case BarrelLine::Dotted:
                    for (float start = DashLength; start < end; start += DashDistance)
                        AddLinePiece(way, start, std::min(start + DashLength, end), Dotted, color, marks);
                    break;
                case BarrelLine::Solid:
                    AddLinePiece(way, 0.0f, end, Solid, color, marks);
                    break;
                case BarrelLine::Fading:
                    AddLinePiece(way, 0.0f, end, Fading, color, marks);
                    break;
            }
        }
    }

    glm::vec3 GetColor(AimColor color)
    {
        // In the order of AimColor.
        constexpr std::array Colors{
            glm::vec3(1.0f, 1.0f, 1.0f),   glm::vec3(0.43f, 1.0f, 0.29f), glm::vec3(1.0f, 0.88f, 0.22f),
            glm::vec3(1.0f, 0.60f, 0.12f), glm::vec3(1.0f, 0.23f, 0.17f), glm::vec3(0.31f, 0.85f, 1.0f),
        };
        static_assert(Colors.size() == AimColorNames.size());

        return Colors.at(static_cast<std::size_t>(std::to_underlying(color)));
    }

    void AddAimMarks(const glm::vec3& aimPoint, const BarrelView& barrel, const AimSettings& settings, float reloading,
                     const Renderer::Camera& camera, std::vector<Renderer::Mark>& marks)
    {
        const glm::vec3 color = GetColor(settings.color);
        const float loadedRadius = FullRadius * static_cast<float>(settings.size) / 100.0f;

        // The line stops before the figure and does not cover it.
        const float distanceToAim = loadedRadius * 1.15f;
        const auto firstMark = static_cast<std::ptrdiff_t>(marks.size());
        AddLine(settings.line, FindLineWay(barrel, aimPoint, distanceToAim), color, marks);

        // Only the line is in the list so far that this call has made.
        constexpr float HiddenReloading = 0.80f;
        constexpr float ShownReloading = 0.55f;
        const float lineOpacity = 1.0f - glm::smoothstep(ShownReloading, HiddenReloading, reloading);
        for (Renderer::Mark& mark : marks | std::views::drop(firstMark))
            mark.color.a *= lineOpacity;

        Sheet sheet{.middle = aimPoint};
        if (settings.position == AimPosition::FacingScreen)
        {
            const Renderer::CameraAxes axes = Renderer::CalculateAxes(camera);
            sheet.right = axes.right;
            sheet.up = axes.up;
        }

        // First the dark edge of the whole figure, so that no part of it lies over the color.
        constexpr float EdgeWidth = LineWidth * 0.55f;
        constexpr float Growth = 0.4f; // Right after a shot
        constexpr float LostOpacity = 0.5f;
        const float radius = loadedRadius * (1.0f + reloading * Growth);
        const float opacity = 1.0f - reloading * LostOpacity;
        const Figure& figure = Figures.at(static_cast<std::size_t>(std::to_underlying(settings.shape)));
        AddFigure(figure, sheet, radius, glm::vec4(EdgeColor, EdgeOpacity * opacity), EdgeWidth, marks);
        AddFigure(figure, sheet, radius, glm::vec4(color, opacity), 0.0f, marks);
    }
}
