#include "Renderer/MeshOrder.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cmath>
#include <limits>
#include <optional>
#include <unordered_map>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr std::size_t CornersPerTriangle = 3;
        constexpr std::uint32_t Nowhere = std::numeric_limits<std::uint32_t>::max();

        // More than video cards remember, which works well with all of them.
        constexpr std::size_t CacheSize = 32;

        // How good it is to use a vertex next. The numbers come from "Linear-Speed Vertex Cache Optimisation", Tom Forsyth,
        // 2006.
        float RateVertex(std::uint32_t cachePlace, std::uint32_t openTriangleCount)
        {
            if (openTriangleCount == 0)
                return 0.0f;

            // The corners of the last triangle are rated a little lower, or else long thin strips would come out.
            constexpr float LastTriangleRating = 0.75f;
            float rating = 0.0f;
            if (cachePlace < CornersPerTriangle)
                rating = LastTriangleRating;
            else if (cachePlace < CacheSize)
                rating = std::pow(1.0f - static_cast<float>(cachePlace - CornersPerTriangle) /
                                             static_cast<float>(CacheSize - CornersPerTriangle),
                                  1.5f);

            // A vertex with few open triangles should be finished: later it would have to be calculated again for them.
            return rating + 2.0f / std::sqrt(static_cast<float>(openTriangleCount));
        }

        // Gives the vertices new numbers in the order of their first use, changes the indices and returns the old numbers.
        std::vector<std::uint32_t> RenumberVertices(std::vector<std::uint32_t>& indices, std::size_t vertexCount)
        {
            std::vector<std::uint32_t> newNumbers(vertexCount, Nowhere);
            std::vector<std::uint32_t> oldNumbers;
            for (std::uint32_t& index : indices)
            {
                if (newNumbers[index] == Nowhere)
                {
                    newNumbers[index] = static_cast<std::uint32_t>(oldNumbers.size());
                    oldNumbers.push_back(index);
                }
                index = newNumbers[index];
            }

            return oldNumbers;
        }
    }

    std::vector<std::uint32_t> SortTriangles(std::span<const std::uint32_t> indices, std::size_t vertexCount)
    {
        assert(indices.size() % CornersPerTriangle == 0);

        // The triangles of every vertex, one list after the other. Those that are still open stand at the front of each list.
        std::vector<std::uint32_t> openCounts(vertexCount, 0);
        for (const std::uint32_t index : indices)
            ++openCounts[index];
        std::vector<std::uint32_t> firstPlaces(vertexCount, 0);
        for (std::size_t vertex = 1; vertex < vertexCount; ++vertex)
            firstPlaces[vertex] = firstPlaces[vertex - 1] + openCounts[vertex - 1];
        std::vector<std::uint32_t> trianglesOfVertices(indices.size());
        std::vector<std::uint32_t> nextPlaces = firstPlaces;
        for (std::size_t corner = 0; corner < indices.size(); ++corner)
            trianglesOfVertices[nextPlaces[indices[corner]]++] = static_cast<std::uint32_t>(corner / CornersPerTriangle);

        const auto getOpenTriangles = [&](std::uint32_t vertex)
        { return std::span(trianglesOfVertices).subspan(firstPlaces[vertex], openCounts[vertex]); };

        std::vector<float> ratings(vertexCount);
        for (std::size_t vertex = 0; vertex < vertexCount; ++vertex)
            ratings[vertex] = RateVertex(Nowhere, openCounts[vertex]);

        const std::size_t triangleCount = indices.size() / CornersPerTriangle;
        std::vector<bool> isDone(triangleCount, false);
        std::vector<std::uint32_t> cache; // The last used vertex comes first
        std::vector<std::uint32_t> sorted;
        sorted.reserve(indices.size());
        std::size_t firstOpen = 0;
        while (sorted.size() < indices.size())
        {
            // The best triangle is next to one of the last ones.
            std::optional<std::uint32_t> best;
            float bestRating = 0.0f;
            for (const std::uint32_t vertex : cache)
                for (const std::uint32_t triangle : getOpenTriangles(vertex))
                {
                    const auto corners = indices.subspan(triangle * CornersPerTriangle, CornersPerTriangle);
                    const float rating = ratings[corners[0]] + ratings[corners[1]] + ratings[corners[2]];
                    if (!best.has_value() || rating > bestRating)
                    {
                        best = triangle;
                        bestRating = rating;
                    }
                }

            // Nothing is left there, so the mesh goes on somewhere else.
            if (!best.has_value())
            {
                while (isDone[firstOpen])
                    ++firstOpen;
                best = static_cast<std::uint32_t>(firstOpen);
            }

            isDone[*best] = true;
            const auto corners = indices.subspan(*best * CornersPerTriangle, CornersPerTriangle);
            sorted.append_range(corners);
            for (const std::uint32_t vertex : corners)
            {
                const std::span<std::uint32_t> open = getOpenTriangles(vertex);
                std::iter_swap(std::ranges::find(open, *best), open.end() - 1);
                --openCounts[vertex];

                std::erase(cache, vertex);
                cache.insert(cache.begin(), vertex);
            }

            for (std::size_t place = 0; place < cache.size(); ++place)
                ratings[cache[place]] =
                    RateVertex(place < CacheSize ? static_cast<std::uint32_t>(place) : Nowhere, openCounts[cache[place]]);
            cache.resize(std::min(cache.size(), CacheSize));
        }

        return sorted;
    }

    MeshData SortMesh(const MeshData& mesh)
    {
        MeshData sorted{.indices = SortTriangles(mesh.indices, mesh.vertices.size())};
        for (const std::uint32_t vertex : RenumberVertices(sorted.indices, mesh.vertices.size()))
            sorted.vertices.push_back(mesh.vertices[vertex]);

        return sorted;
    }

    MeshShape CollectShape(const MeshData& mesh)
    {
        // Compared bit by bit: only exactly the same places are one.
        using Bits = std::array<std::uint32_t, 3>;

        struct Hash
        {
            std::size_t operator()(const Bits& bits) const noexcept
            {
                std::size_t hash = 0;
                for (const std::uint32_t number : bits)
                    hash = (hash ^ number) * 0x9E3779B97F4A7C15u ^ (hash >> 29);

                return hash;
            }
        };

        std::unordered_map<Bits, std::uint32_t, Hash> numbers;
        numbers.reserve(mesh.vertices.size());
        std::vector<glm::vec3> positions;
        std::vector<std::uint32_t> newNumbers;
        newNumbers.reserve(mesh.vertices.size());
        for (const Vertex& vertex : mesh.vertices)
        {
            const auto [found, isNew] =
                numbers.try_emplace(std::bit_cast<Bits>(vertex.position), static_cast<std::uint32_t>(positions.size()));
            if (isNew)
                positions.push_back(vertex.position);
            newNumbers.push_back(found->second);
        }

        std::vector<std::uint32_t> indices;
        indices.reserve(mesh.indices.size());
        for (const std::uint32_t index : mesh.indices)
            indices.push_back(newNumbers[index]);

        MeshShape shape{.indices = SortTriangles(indices, positions.size())};
        for (const std::uint32_t vertex : RenumberVertices(shape.indices, positions.size()))
            shape.positions.push_back(positions[vertex]);

        return shape;
    }
}
