#include "Renderer/MeshData.h"

#include <glm/geometric.hpp>
#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>

namespace SmallCaliber::Renderer
{
    TEST(MeshDataTests, CubeHasFourVerticesAndTwoTrianglesPerSide)
    {
        const MeshData cube = CreateCube(1.0f);

        EXPECT_EQ(cube.vertices.size(), 6 * 4);
        EXPECT_EQ(cube.indices.size(), 6 * 2 * 3);
    }

    TEST(MeshDataTests, CubeHasTheAskedSizeAroundTheOrigin)
    {
        for (const Vertex& vertex : CreateCube(3.0f).vertices)
            for (int axis = 0; axis < 3; ++axis)
                EXPECT_FLOAT_EQ(std::abs(vertex.position[axis]), 1.5f);
    }

    // A triangle with the wrong order of its corners is invisible from outside.
    TEST(MeshDataTests, TrianglesOfCubeAreCounterClockwiseFromOutside)
    {
        const MeshData cube = CreateCube(2.0f);

        for (std::size_t index = 0; index < cube.indices.size(); index += 3)
        {
            const Vertex& first = cube.vertices.at(cube.indices[index]);
            const Vertex& second = cube.vertices.at(cube.indices[index + 1]);
            const Vertex& third = cube.vertices.at(cube.indices[index + 2]);

            const glm::vec3 front =
                glm::normalize(glm::cross(second.position - first.position, third.position - first.position));

            EXPECT_EQ(front, first.normal);
            EXPECT_GT(glm::dot(front, first.position), 0.0f); // Away from the middle of the cube
        }
    }
}
