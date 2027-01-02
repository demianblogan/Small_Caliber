#include "Renderer/ScreenArea.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec4.hpp>

namespace SmallCaliber::Renderer
{
    void ScreenArea::Add(const glm::mat4& viewProjection, const glm::vec3& position, float radius)
    {
        const glm::vec4 middle = viewProjection * glm::vec4(position, 1.0f);
        const auto findReach = [&](int row)
        { return radius * glm::length(glm::vec3(viewProjection[0][row], viewProjection[1][row], viewProjection[2][row])); };
        const float nearest = middle.w - findReach(3);
        const float farthest = middle.w + findReach(3);

        // It is around the camera or begins behind it.
        constexpr float SmallestDistance = 0.01f;
        if (farthest < SmallestDistance)
            return;
        if (nearest < SmallestDistance)
        {
            m_lowest = glm::vec2(-1.0f);
            m_highest = glm::vec2(1.0f);
            return;
        }

        const glm::vec2 reach(findReach(0), findReach(1));
        const glm::vec2 low = glm::vec2(middle) - reach;
        const glm::vec2 high = glm::vec2(middle) + reach;
        m_lowest = glm::min(m_lowest, glm::min(low / nearest, low / farthest));
        m_highest = glm::max(m_highest, glm::max(high / nearest, high / farthest));
    }

    std::optional<ScreenArea::Rectangle> ScreenArea::FindPixels(Platform::WindowSize size) const
    {
        constexpr float Margin = 2.0f; // For the neighbors that are mixed at the edge, in pixels
        const glm::vec2 pixels(static_cast<float>(size.width), static_cast<float>(size.height));
        const glm::vec2 lowest = glm::clamp(glm::vec2(m_lowest.x, -m_highest.y), -2.0f, 2.0f);
        const glm::vec2 highest = glm::clamp(glm::vec2(m_highest.x, -m_lowest.y), -2.0f, 2.0f);
        const Rectangle rectangle{
            .lowest = glm::ivec2(glm::clamp(glm::floor((lowest * 0.5f + 0.5f) * pixels - Margin), glm::vec2(0.0f), pixels)),
            .highest = glm::ivec2(glm::clamp(glm::ceil((highest * 0.5f + 0.5f) * pixels + Margin), glm::vec2(0.0f), pixels)),
        };
        if (rectangle.lowest.x >= rectangle.highest.x || rectangle.lowest.y >= rectangle.highest.y)
            return std::nullopt;

        return rectangle;
    }
}
