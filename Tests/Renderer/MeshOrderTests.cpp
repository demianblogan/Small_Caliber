#include "Renderer/MeshOrder.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <random>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr std::uint32_t Side = 40; // Of the grid, in cells

        // A flat grid whose triangles lie in the worst order: a random one that is the same every time.
        MeshData CreateMixedGrid()
        {
            MeshData grid;
            for (std::uint32_t row = 0; row <= Side; ++row)
                for (std::uint32_t column = 0; column <= Side; ++column)
                    grid.vertices.push_back(Vertex{.position = {static_cast<float>(column), 0.0f, static_cast<float>(row)}});

            std::vector<std::array<std::uint32_t, 3>> triangles;
            for (std::uint32_t row = 0; row < Side; ++row)
                for (std::uint32_t column = 0; column < Side; ++column)
                {
                    const std::uint32_t corner = row * (Side + 1) + column;
                    triangles.push_back({corner, corner + Side + 1, corner + 1});
                    triangles.push_back({corner + 1, corner + Side + 1, corner + Side + 2});
                }
            std::mt19937 random(1);
            for (std::size_t last = triangles.size() - 1; last > 0; --last)
                std::swap(triangles[last], triangles[random() % (last + 1)]);
            for (const auto& triangle : triangles)
                grid.indices.append_range(triangle);

            return grid;
        }

        // How many vertices a card calculates for a triangle if it remembers the last 16.
        float CountCalculations(const std::vector<std::uint32_t>& indices)
        {
            std::vector<std::uint32_t> calculated;
            for (const std::uint32_t index : indices)
                if (const auto start = calculated.end() - std::min<std::ptrdiff_t>(std::ssize(calculated), 16);
                    std::find(start, calculated.end(), index) == calculated.end())
                    calculated.push_back(index);

            return static_cast<float>(calculated.size()) / (static_cast<float>(indices.size()) / 3.0f);
        }

        // The places of the corners of all triangles, in an order that depends only on the triangles.
        template <typename GetPosition>
        std::vector<std::array<float, 9>> CollectTriangles(const std::vector<std::uint32_t>& indices, GetPosition getPosition)
        {
            std::vector<std::array<float, 9>> triangles(indices.size() / 3);
            for (std::size_t corner = 0; corner < indices.size(); ++corner)
            {
                const glm::vec3 position = getPosition(indices[corner]);
                for (int axis = 0; axis < 3; ++axis)
                    triangles[corner / 3][corner % 3 * 3 + axis] = position[axis];
            }
            std::ranges::sort(triangles);

            return triangles;
        }
    }

    TEST(MeshOrderTests, SortedMeshHasTheSameTriangles)
    {
        const MeshData grid = CreateMixedGrid();
        const MeshData sorted = SortMesh(grid);

        EXPECT_EQ(sorted.vertices.size(), grid.vertices.size());
        EXPECT_EQ(CollectTriangles(sorted.indices, [&](std::uint32_t index) { return sorted.vertices[index].position; }),
                  CollectTriangles(grid.indices, [&](std::uint32_t index) { return grid.vertices[index].position; }));
    }

    TEST(MeshOrderTests, SortedTrianglesNeedFewCalculations)
    {
        const MeshData grid = CreateMixedGrid();

        EXPECT_GT(CountCalculations(grid.indices), 2.5f);
        EXPECT_LT(CountCalculations(SortMesh(grid).indices), 0.8f);
    }

    TEST(MeshOrderTests, VerticesFollowTheTriangles)
    {
        std::uint32_t next = 0;
        for (const std::uint32_t index : SortMesh(CreateMixedGrid()).indices)
        {
            ASSERT_LE(index, next);
            next = std::max(next, index + 1);
        }
    }

    TEST(MeshOrderTests, ShapeOfACubeHasEightCorners)
    {
        // Each side has its own four vertices because of the light.
        const MeshData cube = CreateCube(2.0f);
        const MeshShape shape = CollectShape(cube);

        EXPECT_EQ(cube.vertices.size(), 24u);
        EXPECT_EQ(shape.positions.size(), 8u);
        EXPECT_EQ(CollectTriangles(shape.indices, [&](std::uint32_t index) { return shape.positions[index]; }),
                  CollectTriangles(cube.indices, [&](std::uint32_t index) { return cube.vertices[index].position; }));
    }

    TEST(MeshOrderTests, EmptyMeshStaysEmpty)
    {
        EXPECT_TRUE(SortMesh(MeshData{}).indices.empty());
        EXPECT_TRUE(CollectShape(MeshData{}).positions.empty());
    }
}
