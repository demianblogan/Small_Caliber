#include "Renderer/Jitter.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // The Halton sequence: numbers between 0 and 1 that fill the space evenly, however many of them are taken.
        float CalculateHalton(std::uint32_t index, std::uint32_t base) noexcept
        {
            float result = 0.0f;
            float part = 1.0f;
            for (; index > 0; index /= base)
            {
                part /= static_cast<float>(base);
                result += part * static_cast<float>(index % base);
            }

            return result;
        }
    }

    std::uint32_t CalculateJitterLength(Platform::WindowSize sceneSize, Platform::WindowSize pictureSize) noexcept
    {
        // FSR calculates the same number by itself, so the rounding must be the same too.
        const float ratio = static_cast<float>(pictureSize.width) / static_cast<float>(sceneSize.width);

        return static_cast<std::uint32_t>(static_cast<float>(JitterLength) * ratio * ratio);
    }

    glm::vec2 CalculateJitter(std::uint32_t frameNumber, std::uint32_t length) noexcept
    {
        // The number 0 of the sequence is a corner of the pixel.
        const std::uint32_t index = frameNumber % length + 1;

        return glm::vec2(CalculateHalton(index, 2), CalculateHalton(index, 3)) - 0.5f;
    }

    float CalculateSampleTurn(std::uint32_t frameNumber) noexcept
    {
        // The golden ratio: every turn falls into the largest gap between the earlier ones. The number of the frame starts
        // anew now and then, because a large one would leave no digits for the fraction.
        constexpr float GoldenRatio = 0.61803399f;
        constexpr std::uint32_t Length = 1024;

        return glm::fract(static_cast<float>(frameNumber % Length) * GoldenRatio);
    }

    glm::vec2 ConvertJitter(const glm::vec2& jitter, Platform::WindowSize pictureSize) noexcept
    {
        return glm::vec2(2.0f * jitter.x / static_cast<float>(pictureSize.width),
                         -2.0f * jitter.y / static_cast<float>(pictureSize.height));
    }

    glm::mat4 MovePicture(const glm::mat4& viewProjection, const glm::vec2& convertedJitter)
    {
        return glm::translate(glm::mat4(1.0f), glm::vec3(convertedJitter, 0.0f)) * viewProjection;
    }
}
