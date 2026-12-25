#pragma once

#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace SmallCaliber::Renderer
{
    struct Vertex
    {
        glm::vec3 position{0.0f};

        // Points away from the surface, length 1. Light is calculated from it.
        glm::vec3 normal{0.0f};
    };

    // A 3D shape in ordinary memory, before it goes to the video card.
    struct MeshData
    {
        std::vector<Vertex> vertices;

        // Three for each triangle: the numbers of its vertices, counter-clockwise when seen from the front. Triangles that
        // share a corner share its vertex.
        std::vector<std::uint32_t> indices;
    };

    // A cube around the origin; the length of its edge is in meters.
    [[nodiscard]] MeshData CreateCube(float edgeLength);
}
