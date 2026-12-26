#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <cstdint>
#include <vector>

namespace SmallCaliber::Renderer
{
    struct Vertex
    {
        glm::vec3 position{0.0f};

        // Points away from the surface, length 1. Light is calculated from it.
        glm::vec3 normal{0.0f};

        // The direction on the surface in which the texture goes to the right. The bitangent, which goes along the other
        // axis of the texture, is cross(normal, tangent) * w; w is 1 or -1.
        glm::vec4 tangent{0.0f};

        // From 0 to 1; (0, 0) is the upper left corner of the texture.
        glm::vec2 textureCoordinates{0.0f};
    };

    // A 3D shape in ordinary memory, before it goes to the video card.
    struct MeshData
    {
        std::vector<Vertex> vertices;

        // Three for each triangle: the numbers of its vertices, counter-clockwise when seen from the front. Triangles that
        // share a corner share its vertex.
        std::vector<std::uint32_t> indices;
    };

    // A cube around the origin; the length of its edge is in meters. Every side shows the whole texture.
    [[nodiscard]] MeshData CreateCube(float edgeLength);

    // A flat piece of ground around the origin that faces up. The texture is repeated and has this length on the ground, in
    // meters. One of its corners is at the origin.
    [[nodiscard]] MeshData CreatePlane(float width, float depth, float textureLength);
}
