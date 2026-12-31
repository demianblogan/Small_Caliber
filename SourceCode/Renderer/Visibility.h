#pragma once

#include "Renderer/MeshData.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <span>

namespace SmallCaliber::Renderer
{
    // A ball around a shape, for quick questions about where it is.
    struct BoundingSphere
    {
        glm::vec3 middle{0.0f};
        float radius = 0.0f;
    };

    [[nodiscard]] BoundingSphere CalculateBoundingSphere(std::span<const Vertex> vertices);

    // The ball after the shape inside of it was moved, turned or stretched.
    [[nodiscard]] BoundingSphere TransformSphere(const BoundingSphere& sphere, const glm::mat4& transform);

    // What a camera or the sun can see: the space between the four sides of its picture. The near and the far end are left
    // out.
    class VisibleSpace
    {
    public:
        // The matrix takes a point of the world to its place in the picture.
        explicit VisibleSpace(const glm::mat4& viewProjection);

        // Can be true for a ball that is a little outside, next to a corner. It is never false for one that is seen.
        [[nodiscard]] bool Contains(const BoundingSphere& sphere) const;

        // Whether the shadow of the ball can be seen: on the ground or on anything in between. The direction points up.
        [[nodiscard]] bool ContainsShadow(const BoundingSphere& sphere, const glm::vec3& directionToSun) const;

    private:
        // The distance from a side is dot(xyz, point) + w, positive on the inner side.
        std::array<glm::vec4, 4> m_sides;
    };
}
