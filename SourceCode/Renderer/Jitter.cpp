#include "Renderer/Jitter.h"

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

    glm::vec2 CalculateJitter(std::uint32_t frameNumber) noexcept
    {
        // The number 0 of the sequence is a corner of the pixel.
        const std::uint32_t index = frameNumber % JitterLength + 1;

        return glm::vec2(CalculateHalton(index, 2), CalculateHalton(index, 3)) - 0.5f;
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
