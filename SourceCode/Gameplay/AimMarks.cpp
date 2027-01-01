#include "Gameplay/AimMarks.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Half of the height of the aim at its usual size. In meters, like everything here.
        constexpr float FullRadius = 1.1f;
        constexpr float LineWidth = 0.085f;

        // As on the screen (sRGB).
        constexpr glm::vec3 White(1.0f);
        constexpr glm::vec3 Red(0.94f, 0.13f, 0.06f);

        constexpr float EdgeWidth = LineWidth * 0.55f;
        constexpr glm::vec4 DarkEdge(0.0f, 0.0f, 0.0f, 0.7f);
        constexpr glm::vec4 WhiteEdge(1.0f);

        // --- Figures ---------------------------------------------------------------------------------------------------

        // The plane that a figure is drawn on.
        struct Sheet
        {
            glm::vec3 middle{0.0f};
            glm::vec3 right{1.0f, 0.0f, 0.0f};
            glm::vec3 up{0.0f, 1.0f, 0.0f};
        };

        struct Stroke
        {
            glm::vec2 from{0.0f};
            glm::vec2 to{0.0f};
        };

        struct Pen
        {
            float width = LineWidth;
            float edgeWidth = EdgeWidth;
            glm::vec4 color{1.0f};
            glm::vec4 edgeColor = DarkEdge;
        };

        Sheet CreateSheet(const glm::vec3& middle, const Renderer::Camera& camera)
        {
            const Renderer::CameraAxes axes = Renderer::CalculateAxes(camera);

            return Sheet{.middle = middle, .right = axes.right, .up = axes.up};
        }

        // First the edges of all strokes, so that no part of them lies over the color.
        void AddStrokes(std::span<const Stroke> strokes, const Sheet& sheet, const Pen& pen,
                        std::vector<Renderer::Mark>& marks)
        {
            for (const bool isEdge : {true, false})
            {
                // The ends reach half a line farther, so that two strokes meet in a sharp corner.
                const float halfWidth = pen.width * 0.5f + (isEdge ? pen.edgeWidth : 0.0f);
                for (const Stroke& stroke : strokes)
                {
                    const glm::vec2 middle = (stroke.from + stroke.to) * 0.5f;
                    const glm::vec2 way = stroke.to - stroke.from;
                    const glm::vec2 forward = glm::normalize(way);
                    marks.push_back(Renderer::Mark{.position = sheet.middle + sheet.right * middle.x + sheet.up * middle.y,
                                                   .right = sheet.right * forward.y - sheet.up * forward.x,
                                                   .halfWidth = halfWidth,
                                                   .up = sheet.right * forward.x + sheet.up * forward.y,
                                                   .halfHeight = glm::length(way) * 0.5f + halfWidth,
                                                   .color = isEdge ? pen.edgeColor : pen.color});
                }
            }
        }

        void AddDot(const Sheet& sheet, float radius, const Pen& pen, std::vector<Renderer::Mark>& marks)
        {
            for (const bool isEdge : {true, false})
            {
                // A line as wide as the radius fills the ring.
                const float wholeRadius = radius + (isEdge ? pen.edgeWidth : 0.0f);
                marks.push_back(Renderer::Mark{.position = sheet.middle,
                                               .ringWidth = wholeRadius,
                                               .right = sheet.right,
                                               .halfWidth = wholeRadius,
                                               .up = sheet.up,
                                               .halfHeight = wholeRadius,
                                               .color = isEdge ? pen.edgeColor : pen.color});
            }
        }

        // Around the box as the camera sees it.
        struct Frame
        {
            Sheet sheet;
            glm::vec2 halfSize{0.0f};
        };

        Frame FindFrame(const TargetBox& target, const Renderer::Camera& camera)
        {
            constexpr float Gap = 0.2f; // Between the tank and the frame

            Frame frame{.sheet = CreateSheet(target.position + glm::vec3(0.0f, target.size.y * 0.5f, 0.0f), camera),
                        .halfSize = glm::vec2(Gap)};
            const glm::vec3 boxRight(std::cos(target.heading), 0.0f, -std::sin(target.heading));
            const glm::vec3 boxBack(std::sin(target.heading), 0.0f, std::cos(target.heading));
            for (const glm::vec3& side :
                 {boxRight * target.size.x, boxBack * target.size.z, glm::vec3(0.0f, target.size.y, 0.0f)})
                frame.halfSize +=
                    glm::abs(glm::vec2(glm::dot(side, frame.sheet.right), glm::dot(side, frame.sheet.up))) * 0.5f;

            return frame;
        }

        // Fast at first, then slower and slower.
        float SlowDown(float share)
        {
            const float rest = 1.0f - std::clamp(share, 0.0f, 1.0f);

            return 1.0f - rest * rest * rest;
        }

        // --- The line --------------------------------------------------------------------------------------------------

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

        void AddDottedLine(const LineWay& way, float opacity, std::vector<Renderer::Mark>& marks)
        {
            constexpr float DashLength = 0.4f;
            constexpr float DashDistance = 0.9f; // From the start of a dash to the start of the next one
            constexpr float HalfWidth = LineWidth * 0.4f;
            constexpr float DashEdgeWidth = LineWidth * 0.45f;
            constexpr float Opacity = 0.8f;

            for (float start = DashLength; start < way.length; start += DashDistance)
            {
                const float end = std::min(start + DashLength, way.length);
                Renderer::Mark dash{
                    .position = way.start + way.forward * ((start + end) * 0.5f),
                    .right = glm::normalize(glm::vec3(-way.forward.z, 0.0f, way.forward.x)),
                    .halfWidth = HalfWidth + DashEdgeWidth,
                    .up = way.forward,
                    .halfHeight = (end - start) * 0.5f,
                    .color = DarkEdge * glm::vec4(White, Opacity * opacity),
                };
                marks.push_back(dash);

                dash.halfWidth = HalfWidth;
                dash.color = glm::vec4(White, Opacity * opacity);
                marks.push_back(dash);
            }
        }
    }

    void AddAimMarks(const glm::vec3& aimPoint, const BarrelView& barrel, const AimLook& look, const Renderer::Camera& camera,
                     std::vector<Renderer::Mark>& marks)
    {
        const float loadedRadius = FullRadius * look.size;

        // The line stops before the cross and does not cover it.
        constexpr float HiddenReloading = 0.80f;
        constexpr float ShownReloading = 0.55f;
        AddDottedLine(FindLineWay(barrel, aimPoint, loadedRadius * 1.15f),
                      1.0f - glm::smoothstep(ShownReloading, HiddenReloading, look.reloading), marks);

        constexpr float Growth = 0.4f; // Right after a shot
        constexpr float LostOpacity = 0.5f;
        const float radius = loadedRadius * (1.0f + look.reloading * Growth);
        const glm::vec4 opacity(White, 1.0f - look.reloading * LostOpacity);
        const Pen pen{.color = glm::vec4(glm::mix(White, Red, look.lockShare), 1.0f) * opacity,
                      .edgeColor = glm::mix(DarkEdge, WhiteEdge, look.lockShare) * opacity};

        constexpr float InnerEnd = 0.42f; // Of the radius
        constexpr float DotRadius = 0.1f;
        const float inner = InnerEnd * radius;
        const std::array strokes{
            Stroke{.from = {0.0f, inner}, .to = {0.0f, radius}},
            Stroke{.from = {0.0f, -inner}, .to = {0.0f, -radius}},
            Stroke{.from = {inner, 0.0f}, .to = {radius, 0.0f}},
            Stroke{.from = {-inner, 0.0f}, .to = {-radius, 0.0f}},
        };
        const Sheet sheet = CreateSheet(aimPoint, camera);
        AddStrokes(strokes, sheet, pen, marks);
        AddDot(sheet, DotRadius * radius, pen, marks);
    }

    glm::vec3 FindFrameTop(const TargetBox& target, const Renderer::Camera& camera)
    {
        const Frame frame = FindFrame(target, camera);

        return frame.sheet.middle + frame.sheet.up * frame.halfSize.y;
    }

    void AddTargetCorners(const TargetBox& target, float lockShare, const Renderer::Camera& camera,
                          std::vector<Renderer::Mark>& marks)
    {
        constexpr float StrokeLength = 0.6f;
        constexpr float FarGrowth = 0.45f; // Of the corners that have just appeared
        constexpr float Width = LineWidth * 1.15f;

        if (lockShare <= 0.0f)
            return;

        const auto [sheet, closedHalfSize] = FindFrame(target, camera);
        const glm::vec2 halfSize = closedHalfSize * (1.0f + FarGrowth * (1.0f - SlowDown(lockShare)));

        std::vector<Stroke> strokes;
        for (const float x : {-1.0f, 1.0f})
            for (const float y : {-1.0f, 1.0f})
            {
                const glm::vec2 corner = halfSize * glm::vec2(x, y);
                strokes.push_back(Stroke{.from = corner, .to = corner - glm::vec2(x * StrokeLength, 0.0f)});
                strokes.push_back(Stroke{.from = corner, .to = corner - glm::vec2(0.0f, y * StrokeLength)});
            }
        AddStrokes(
            strokes, sheet,
            Pen{.width = Width, .color = glm::vec4(Red, lockShare), .edgeColor = WhiteEdge * glm::vec4(White, lockShare)},
            marks);
    }

    void AddHitCross(const glm::vec3& aimPoint, float size, float age, bool isDestroyed, const Renderer::Camera& camera,
                     std::vector<Renderer::Mark>& marks)
    {
        // In seconds.
        constexpr float JumpTime = 0.12f;
        constexpr float FadingTime = 0.18f;
        const float life = isDestroyed ? 0.95f : 0.45f;
        if (age < 0.0f || age >= life)
            return;

        const float jump = SlowDown(age / JumpTime);
        const float radius = FullRadius * size * (isDestroyed ? 1.35f : 1.0f);
        const float inner = radius * glm::mix(0.1f, 0.5f, jump);
        const float outer = radius * glm::mix(0.5f, 0.98f, jump);
        std::array<Stroke, 4> strokes;
        for (std::size_t index = 0; index < strokes.size(); ++index)
        {
            constexpr float Slant = 0.7071f;
            const glm::vec2 direction(index % 2 == 0 ? Slant : -Slant, index < 2 ? Slant : -Slant);
            strokes[index] = Stroke{.from = direction * inner, .to = direction * outer};
        }

        const glm::vec4 opacity(White, std::min((life - age) / FadingTime, 1.0f));
        const Pen pen{.width = LineWidth * (isDestroyed ? 1.8f : 1.4f),
                      .color = glm::vec4(isDestroyed ? Red : White, 1.0f) * opacity,
                      .edgeColor = (isDestroyed ? WhiteEdge : DarkEdge) * opacity};
        AddStrokes(strokes, CreateSheet(aimPoint, camera), pen, marks);
    }
}
