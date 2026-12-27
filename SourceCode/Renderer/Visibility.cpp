#include "Renderer/Visibility.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace SmallCaliber::Renderer
{
    BoundingSphere CalculateBoundingSphere(std::span<const Vertex> vertices)
    {
        if (vertices.empty())
            return {};

        glm::vec3 low(std::numeric_limits<float>::max());
        glm::vec3 high(std::numeric_limits<float>::lowest());
        for (const Vertex& vertex : vertices)
        {
            low = glm::min(low, vertex.position);
            high = glm::max(high, vertex.position);
        }

        BoundingSphere sphere{.middle = (low + high) * 0.5f};
        for (const Vertex& vertex : vertices)
            sphere.radius = std::max(sphere.radius, glm::distance(sphere.middle, vertex.position));

        return sphere;
    }

    BoundingSphere TransformSphere(const BoundingSphere& sphere, const glm::mat4& transform)
    {
        const auto calculateSquare = [&](int axis)
        {
            const glm::vec3 side(transform[axis]);

            return glm::dot(side, side);
        };
        const float scale = std::sqrt(std::max({calculateSquare(0), calculateSquare(1), calculateSquare(2)}));

        return BoundingSphere{
            .middle = glm::vec3(transform * glm::vec4(sphere.middle, 1.0f)),
            .radius = sphere.radius * scale,
        };
    }

    VisibleSpace::VisibleSpace(const glm::mat4& viewProjection)
    {
        // A point is in the picture if its X and Y are between -W and W.
        const glm::mat4 rows = glm::transpose(viewProjection);
        m_sides = {rows[3] + rows[0], rows[3] - rows[0], rows[3] + rows[1], rows[3] - rows[1]};
        for (glm::vec4& side : m_sides)
            side /= glm::length(glm::vec3(side));
    }

    bool VisibleSpace::Contains(const BoundingSphere& sphere) const
    {
        // The smoothing moves the picture by a part of a pixel, and the matrix is not exact.
        constexpr float Reserve = 0.05f;

        return std::ranges::all_of(m_sides, [&](const glm::vec4& side)
                                   { return glm::dot(side, glm::vec4(sphere.middle, 1.0f)) >= -sphere.radius - Reserve; });
    }
}
