#pragma once

#include "Renderer/ModelData.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // What is known about the form of a tank: needed when it is hit, when it loses parts and when it turns over. The physics
    // of the game sees only a flat box.
    struct TankShape
    {
        using Triangle = std::array<glm::vec3, 3>;

        // The parts that stop shells, in the space of their nodes: the hull and the turret.
        struct Armor
        {
            std::size_t node = 0;
            std::vector<Triangle> triangles;
        };

        std::array<Armor, 2> armor;
        std::vector<std::optional<std::size_t>> parents; // Of all nodes
        std::vector<Renderer::Bounds> bounds;            // Of their meshes, in the space of the nodes
    };

    [[nodiscard]] TankShape CreateTankShape(const Renderer::ModelData& model, std::size_t hull, std::size_t turret);

    // Takes a point of a node to its place in the model. The transforms are those of World::Pose.
    [[nodiscard]] glm::mat4 CalculateNodeTransform(const TankShape& shape, std::span<const glm::mat4> nodeTransforms,
                                                   std::size_t node);

    // A place on the surface, in the space of its node.
    struct ArmorPlace
    {
        std::size_t node = 0;
        glm::vec3 position{0.0f};
    };

    // Where a ray first meets the armor. If it passes by, the nearest corner of the armor. The ray is in the space of the
    // model, its direction has the length 1.
    [[nodiscard]] ArmorPlace FindArmorPlace(const TankShape& shape, std::span<const glm::mat4> nodeTransforms,
                                            const glm::vec3& origin, const glm::vec3& direction);

    // How far the lowest corner of the armor is above the origin of the model when the model is turned like this.
    [[nodiscard]] float FindLowestHeight(const TankShape& shape, std::span<const glm::mat4> nodeTransforms,
                                         const glm::mat4& rotation);
}
