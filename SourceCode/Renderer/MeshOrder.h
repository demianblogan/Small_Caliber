#pragma once

#include "Renderer/MeshData.h"

#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The video card remembers the last few vertices that it has calculated. If triangles that share corners follow each
    // other, it calculates most of the vertices only once. The functions here bring a mesh into such an order; its look stays
    // the same.

    // The same triangles in a better order. The three corners of each of them stay as they are: then the depth of a triangle
    // is exactly the same in every pass, whichever order the pass uses.
    [[nodiscard]] std::vector<std::uint32_t> SortTriangles(std::span<const std::uint32_t> indices, std::size_t vertexCount);

    // Sorts the triangles, and then the vertices in the order in which the triangles need them.
    [[nodiscard]] MeshData SortMesh(const MeshData& mesh);

    // A mesh without everything that a pass for the depth does not need. Vertices that differ only in the light or in the
    // texture are one here, so there are far fewer of them.
    struct MeshShape
    {
        std::vector<glm::vec3> positions;
        std::vector<std::uint32_t> indices;
    };

    // The result is sorted.
    [[nodiscard]] MeshShape CollectShape(const MeshData& mesh);
}
