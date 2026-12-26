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

    // Otherwise the dents of the normal texture would look like bumps.
    TEST(MeshDataTests, TangentsOfCubeFollowTheTexture)
    {
        const MeshData cube = CreateCube(2.0f);

        for (std::size_t index = 0; index < cube.vertices.size(); index += 4)
        {
            const Vertex& lowerLeft = cube.vertices[index];
            const Vertex& lowerRight = cube.vertices[index + 1];
            const Vertex& upperRight = cube.vertices[index + 2];
            const glm::vec3 tangent(lowerLeft.tangent);

            EXPECT_EQ(glm::normalize(lowerRight.position - lowerLeft.position), tangent);
            EXPECT_EQ(glm::normalize(upperRight.position - lowerRight.position),
                      glm::cross(lowerLeft.normal, tangent) * lowerLeft.tangent.w);
            EXPECT_EQ(lowerLeft.textureCoordinates, glm::vec2(0.0f, 1.0f));
            EXPECT_EQ(upperRight.textureCoordinates, glm::vec2(1.0f, 0.0f));
        }
    }

    TEST(MeshDataTests, PlaneFacesUpAndRepeatsItsTexture)
    {
        const MeshData plane = CreatePlane(20.0f, 10.0f, 5.0f);
        ASSERT_EQ(plane.vertices.size(), 4);
        ASSERT_EQ(plane.indices.size(), 6);

        for (std::size_t index = 0; index < plane.indices.size(); index += 3)
        {
            const glm::vec3& first = plane.vertices.at(plane.indices[index]).position;
            const glm::vec3& second = plane.vertices.at(plane.indices[index + 1]).position;
            const glm::vec3& third = plane.vertices.at(plane.indices[index + 2]).position;

            EXPECT_EQ(glm::normalize(glm::cross(second - first, third - first)), glm::vec3(0.0f, 1.0f, 0.0f));
        }

        // From the lower left corner to the upper right one: four repeats along the width, two along the depth.
        EXPECT_EQ(plane.vertices[2].textureCoordinates - plane.vertices[0].textureCoordinates, glm::vec2(4.0f, -2.0f));
        EXPECT_EQ(plane.vertices[2].position, glm::vec3(10.0f, 0.0f, -5.0f));
    }
}
