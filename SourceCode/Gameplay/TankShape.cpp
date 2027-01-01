#include "Gameplay/TankShape.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/matrix.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        Renderer::Bounds CalculateMeshBounds(const Renderer::MeshData& mesh)
        {
            if (mesh.vertices.empty())
                return {};

            Renderer::Bounds bounds{.lowest = mesh.vertices.front().position, .highest = mesh.vertices.front().position};
            for (const Renderer::Vertex& vertex : mesh.vertices)
            {
                bounds.lowest = glm::min(bounds.lowest, vertex.position);
                bounds.highest = glm::max(bounds.highest, vertex.position);
            }

            return bounds;
        }

        TankShape::Armor CreateArmor(const Renderer::ModelData& model, std::size_t node)
        {
            TankShape::Armor armor{.node = node, .triangles = {}};
            if (!model.nodes[node].mesh.has_value())
                return armor;

            const Renderer::MeshData& mesh = model.meshes[*model.nodes[node].mesh];
            armor.triangles.reserve(mesh.indices.size() / 3);
            for (std::size_t index = 0; index + 2 < mesh.indices.size(); index += 3)
                armor.triangles.push_back({mesh.vertices[mesh.indices[index]].position,
                                           mesh.vertices[mesh.indices[index + 1]].position,
                                           mesh.vertices[mesh.indices[index + 2]].position});

            return armor;
        }

        // How far along the ray the triangle is. Empty if the ray passes by.
        std::optional<float> FindDistance(const TankShape::Triangle& triangle, const glm::vec3& origin,
                                          const glm::vec3& direction)
        {
            const glm::vec3 first = triangle[1] - triangle[0];
            const glm::vec3 second = triangle[2] - triangle[0];
            const glm::vec3 across = glm::cross(direction, second);
            const float volume = glm::dot(first, across);
            if (std::abs(volume) < 0.0000001f)
                return std::nullopt;

            const glm::vec3 offset = origin - triangle[0];
            const float firstShare = glm::dot(offset, across) / volume;
            const glm::vec3 side = glm::cross(offset, first);
            const float secondShare = glm::dot(direction, side) / volume;
            if (firstShare < 0.0f || secondShare < 0.0f || firstShare + secondShare > 1.0f)
                return std::nullopt;

            const float distance = glm::dot(second, side) / volume;

            return distance > 0.0f ? std::optional(distance) : std::nullopt;
        }
    }

    TankShape CreateTankShape(const Renderer::ModelData& model, std::size_t hull, std::size_t turret)
    {
        TankShape shape{.armor = {CreateArmor(model, hull), CreateArmor(model, turret)}, .parents = {}, .bounds = {}};
        for (const Renderer::ModelNode& node : model.nodes)
        {
            shape.parents.push_back(node.parent);
            shape.bounds.push_back(node.mesh.has_value() ? CalculateMeshBounds(model.meshes[*node.mesh]) : Renderer::Bounds{});
        }

        return shape;
    }

    glm::mat4 CalculateNodeTransform(const TankShape& shape, std::span<const glm::mat4> nodeTransforms, std::size_t node)
    {
        glm::mat4 transform = nodeTransforms[node];
        for (std::optional<std::size_t> parent = shape.parents[node]; parent.has_value(); parent = shape.parents[*parent])
            transform = nodeTransforms[*parent] * transform;

        return transform;
    }

    ArmorPlace FindArmorPlace(const TankShape& shape, std::span<const glm::mat4> nodeTransforms, const glm::vec3& origin,
                              const glm::vec3& direction)
    {
        ArmorPlace place{.node = shape.armor.front().node};
        ArmorPlace nearestCorner = place;
        float distance = std::numeric_limits<float>::max();
        float cornerDistance = std::numeric_limits<float>::max();
        for (const TankShape::Armor& armor : shape.armor)
        {
            const glm::mat4 toNode = glm::inverse(CalculateNodeTransform(shape, nodeTransforms, armor.node));
            const auto start = glm::vec3(toNode * glm::vec4(origin, 1.0f));
            const auto way = glm::vec3(toNode * glm::vec4(direction, 0.0f));
            for (const TankShape::Triangle& triangle : armor.triangles)
            {
                if (const std::optional<float> found = FindDistance(triangle, start, way);
                    found.has_value() && *found < distance)
                {
                    distance = *found;
                    place = ArmorPlace{.node = armor.node, .position = start + way * *found};
                }

                const glm::vec3 offset = triangle[0] - start;
                const float aside = glm::length(offset - way * glm::dot(offset, way));
                if (aside < cornerDistance)
                {
                    cornerDistance = aside;
                    nearestCorner = ArmorPlace{.node = armor.node, .position = triangle[0]};
                }
            }
        }

        return distance < std::numeric_limits<float>::max() ? place : nearestCorner;
    }

    float FindLowestHeight(const TankShape& shape, std::span<const glm::mat4> nodeTransforms, const glm::mat4& rotation)
    {
        float lowest = std::numeric_limits<float>::max();
        for (const TankShape::Armor& armor : shape.armor)
        {
            const glm::mat4 transform = rotation * CalculateNodeTransform(shape, nodeTransforms, armor.node);
            const glm::vec3 up(transform[0].y, transform[1].y, transform[2].y); // Only the height is needed
            for (const TankShape::Triangle& triangle : armor.triangles)
                for (const glm::vec3& corner : triangle)
                    lowest = std::min(lowest, glm::dot(up, corner) + transform[3].y);
        }

        return lowest < std::numeric_limits<float>::max() ? lowest : 0.0f;
    }
}
