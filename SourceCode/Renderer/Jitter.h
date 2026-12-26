#pragma once

#include "Platform/DisplayResolutions.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <cstdint>

namespace SmallCaliber::Renderer
{
    // After so many frames the places repeat.
    inline constexpr std::uint32_t JitterLength = 8;

    // Every frame looks at another place inside of the pixels, so that several frames together know more than one picture
    // can hold. By how much the picture is moved, in pixels: to the right and down, at most half a pixel.
    [[nodiscard]] glm::vec2 CalculateJitter(std::uint32_t frameNumber) noexcept;

    // The same way in the numbers of the video card, where the whole picture reaches from -1 to 1 and Y points up.
    [[nodiscard]] glm::vec2 ConvertJitter(const glm::vec2& jitter, Platform::WindowSize pictureSize) noexcept;

    // Moves everything that the matrix of a camera shows by a converted jitter.
    [[nodiscard]] glm::mat4 MovePicture(const glm::mat4& viewProjection, const glm::vec2& convertedJitter);
}
