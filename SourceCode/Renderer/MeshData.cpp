#include "Renderer/MeshData.h"

#include <glm/geometric.hpp>

#include <cassert>
#include <initializer_list>

namespace SmallCaliber::Renderer
{
    MeshData CreateCube(float edgeLength)
    {
        assert(edgeLength > 0.0f);

        const float halfEdge = edgeLength * 0.5f;

        // Sides cannot share vertices: at a corner of the cube three of them meet, each with its own normal.
        MeshData cube;
        for (int axis = 0; axis < 3; ++axis)
            for (const float sign : {1.0f, -1.0f})
            {
                glm::vec3 normal(0.0f);
                normal[axis] = sign;

                // Two edges of the side, chosen so that cross(right, up) is the normal: then the corners below go
                // counter-clockwise for somebody who looks at the side from outside.
                glm::vec3 right(0.0f);
                glm::vec3 up(0.0f);
                right[(axis + 1) % 3] = sign;
                up[(axis + 2) % 3] = 1.0f;

                const auto firstVertex = static_cast<std::uint32_t>(cube.vertices.size());
                for (const glm::vec3& corner : {-right - up, right - up, right + up, -right + up})
                    cube.vertices.push_back(Vertex{
                        .position = (normal + corner) * halfEdge,
                        .normal = normal,
                        .tangent = glm::vec4(right, 1.0f),
                        .textureCoordinates = glm::vec2(glm::dot(corner, right), -glm::dot(corner, up)) * 0.5f + 0.5f,
                    });

                for (const std::uint32_t corner : {0u, 1u, 2u, 0u, 2u, 3u})
                    cube.indices.push_back(firstVertex + corner);
            }

        return cube;
    }

    MeshData CreatePlane(float width, float depth, float textureLength)
    {
        assert(width > 0.0f && depth > 0.0f && textureLength > 0.0f);

        MeshData plane;
        for (const glm::vec2& corner :
             {glm::vec2(-0.5f, 0.5f), glm::vec2(0.5f, 0.5f), glm::vec2(0.5f, -0.5f), glm::vec2(-0.5f, -0.5f)})
        {
            const glm::vec2 position = corner * glm::vec2(width, depth);
            plane.vertices.push_back(Vertex{
                .position = glm::vec3(position.x, 0.0f, position.y),
                .normal = glm::vec3(0.0f, 1.0f, 0.0f),
                .tangent = glm::vec4(1.0f, 0.0f, 0.0f, 1.0f),
                .textureCoordinates = position / textureLength,
            });
        }
        plane.indices = {0, 1, 2, 0, 2, 3};

        return plane;
    }
}
