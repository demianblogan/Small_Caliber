#include "UI/EnemyBars.h"

#include "Gameplay/TankDamage.h"
#include "UI/ScreenShapes.h"

#include <glm/common.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

namespace SmallCaliber::UI
{
    namespace
    {
        using Motion = EnemyBarsMotion;
        using namespace Screen;

        // In pixels of a screen with 1920x1080.
        constexpr float Height = 11.0f;
        constexpr float FrameWidth = 3.0f;
        constexpr float CellGap = 3.0f;
        constexpr float CellRadius = 2.5f;

        constexpr glm::vec3 LightRed = FromBytes(255, 154, 122);
        constexpr glm::vec3 MainRed = FromBytes(239, 61, 34);

        struct Cells
        {
            int count = 1;
            float width = 0.0f; // Of one cell

            [[nodiscard]] float CalculateWholeWidth() const
            {
                return static_cast<float>(count) * (width + CellGap) - CellGap;
            }
        };

        Cells CreateCells(float fullHealth)
        {
            constexpr float UsualWidth = 27.0f;
            constexpr float LongestBar = 112.0f;

            const int count = std::max(static_cast<int>(std::ceil(fullHealth / Gameplay::ShellDamage)), 1);

            return Cells{.count = count,
                         .width = std::min(UsualWidth, (LongestBar + CellGap) / static_cast<float>(count) - CellGap)};
        }

        // Flashes white, turns orange, grows and fades.
        void DrawLostPiece(ImDrawList& list, const View& view, glm::vec2 corner, glm::vec2 size, float age, float opacity)
        {
            constexpr float Life = 0.5f;
            constexpr float FlashTime = 0.09f;
            constexpr float RedShare = 0.55f; // Of its life
            if (age >= Life)
                return;

            const float share = age / Life;
            const glm::vec2 grown = size * glm::vec2(1.0f + 0.3f * share, 1.0f + 0.9f * share);
            const glm::vec3 color = age < FlashTime    ? White
                                    : share < RedShare ? FromBytes(255, 177, 60)
                                                       : FromBytes(255, 90, 36);
            FillRectangle(list, view, corner + (size - grown) * 0.5f, grown, CellRadius + 1.0f,
                          ToColor(color, opacity * (1.0f - share * share)));

            // Every shard has its own way, always the same one.
            struct Shard
            {
                glm::vec2 velocity; // In pixels per second
                float spin;         // In radians per second
            };

            constexpr std::array Shards{
                Shard{.velocity = {-72.0f, -85.0f}, .spin = -9.0f}, Shard{.velocity = {-36.0f, -130.0f}, .spin = 7.0f},
                Shard{.velocity = {4.0f, -100.0f}, .spin = 12.0f},  Shard{.velocity = {38.0f, -140.0f}, .spin = -6.0f},
                Shard{.velocity = {75.0f, -90.0f}, .spin = 10.0f},
            };
            constexpr float HalfGravity = 320.0f;
            for (const Shard& shard : Shards)
            {
                const glm::vec2 place = corner + size * 0.5f + shard.velocity * age + glm::vec2(0.0f, HalfGravity * age * age);
                const View shardView = view.Move(place, 1.0f, shard.spin * age);
                const auto fill = [&](float radius, const glm::vec3& shardColor)
                {
                    const std::array corners{glm::vec2(-radius, -radius * 0.8f), glm::vec2(radius, -radius * 0.8f),
                                             glm::vec2(radius, radius * 0.8f), glm::vec2(-radius, radius * 0.8f)};
                    FillPolygon(list, shardView, corners, ToColor(shardColor, opacity * (1.0f - share)));
                };
                fill(3.6f, White);
                fill(2.4f, MainRed);
            }
        }

        void DrawBar(ImDrawList& list, const View& view, const Motion::Bar& bar, double time, float opacity)
        {
            constexpr glm::vec3 Empty = FromBytes(217, 224, 230);
            constexpr glm::vec3 BlinkColor = FromBytes(255, 235, 120);
            constexpr double BlinkSpeed = 9.0; // In radians per second

            const Cells cells = CreateCells(bar.fullHealth);
            const glm::vec2 wholeSize(cells.CalculateWholeWidth(), Height);
            const auto fillFrame = [&](float width, const glm::vec3& color, float frameOpacity)
            {
                FillRectangle(list, view, glm::vec2(-width), wholeSize + 2.0f * width, width + 2.0f,
                              ToColor(color, opacity * frameOpacity));
            };
            for (const float shadowWidth : {1.3f, 2.6f, 3.9f})
                fillFrame(FrameWidth + shadowWidth, Black, 0.13f);
            fillFrame(FrameWidth, White, 1.0f);

            // Only one more shell is needed.
            const float blink =
                bar.health <= Gameplay::ShellDamage ? 0.25f + 0.25f * static_cast<float>(std::sin(time * BlinkSpeed)) : 0.0f;
            const auto findCorner = [&](int cell, float fill)
            { return glm::vec2(static_cast<float>(cell) * (cells.width + CellGap) + fill * cells.width, 0.0f); };
            const auto calculateFill = [](float health, int cell)
            { return std::clamp(health / Gameplay::ShellDamage - static_cast<float>(cell), 0.0f, 1.0f); };
            for (int cell = 0; cell < cells.count; ++cell)
            {
                const glm::vec2 corner = findCorner(cell, 0.0f);
                FillRectangle(list, view, corner, glm::vec2(cells.width, Height), CellRadius, ToColor(Empty, opacity));
                const glm::vec2 size(cells.width * calculateFill(bar.health, cell), Height);
                if (size.x <= 0.0f)
                    continue;

                const Gradient gradient(list);
                FillRectangle(list, view, corner, size, CellRadius, ToColor(White, opacity));
                gradient.Paint(view.Show(corner), glm::mix(LightRed, BlinkColor, blink),
                               view.Show(corner + glm::vec2(0.0f, Height)), glm::mix(MainRed, BlinkColor, blink));
            }
            for (const Motion::Loss& loss : bar.losses)
                for (int cell = 0; cell < cells.count; ++cell)
                {
                    const float start = calculateFill(loss.from, cell);
                    const float end = calculateFill(loss.to, cell);
                    if (end > start)
                        DrawLostPiece(list, view, findCorner(cell, start), glm::vec2((end - start) * cells.width, Height),
                                      static_cast<float>(time - loss.time), opacity);
                }
        }
    }

    void DrawEnemyBars(const EnemyBarsMotion& motion, double time, const Renderer::Camera& camera, float aspectRatio)
    {
        // In seconds.
        constexpr float PopTime = 0.22f;
        constexpr float FallDelay = 0.3f;
        constexpr float FadingDelay = 0.35f;
        constexpr float FadingTime = 0.3f;

        constexpr float FallWay = 40.0f; // In pixels, like the strength
        constexpr float ShakeStrength = 4.0f;

        for (const Motion::Bar& bar : motion.GetBars())
        {
            const std::optional<glm::vec2> place = FindPlace(camera, aspectRatio, bar.place);
            if (!place.has_value())
                continue;

            // It jumps out with the first hit, a little too large for a moment.
            const float popRest = std::min(static_cast<float>(time - bar.losses.front().time) / PopTime, 1.0f) - 1.0f;
            const float pop = 1.0f + 2.7f * popRest * popRest * popRest + 1.7f * popRest * popRest;

            const float hitAge = static_cast<float>(time - bar.losses.back().time);
            const float shake = ShakeStrength * std::exp(-9.0f * hitAge) * std::sin(70.0f * hitAge);

            const float endAge = static_cast<float>(time - bar.endTime.value_or(time));
            const float fall = std::max(endAge - FallDelay, 0.0f) / (static_cast<float>(Motion::TimeAfterEnd) - FallDelay);
            const float opacity = 1.0f - std::clamp((endAge - FadingDelay) / FadingTime, 0.0f, 1.0f);

            const float scale = CalculateScale();
            const View view{.origin = *place + glm::vec2(shake, FallWay * fall * fall) * scale,
                            .scale = scale * std::max(pop, 0.0f)};
            const float width = CreateCells(bar.fullHealth).CalculateWholeWidth();
            DrawBar(*ImGui::GetBackgroundDrawList(), view.Move(glm::vec2(-width, -Height) * 0.5f), bar, time, opacity);
        }
    }
}
