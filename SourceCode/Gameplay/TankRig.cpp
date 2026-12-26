#include "Gameplay/TankRig.h"

#include "Core/Math/Angle.h"
#include "World/Components.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr std::array<std::string_view, SideCount> SideNames{"Left", "Right"};
        constexpr glm::vec3 AxleDirection(1.0f, 0.0f, 0.0f);

        float FindRadius(const Renderer::MeshData& mesh)
        {
            float radius = 0.0f;
            for (const Renderer::Vertex& vertex : mesh.vertices)
                radius = std::max(radius, glm::length(glm::vec2(vertex.position.y, vertex.position.z)));

            return radius;
        }

        TankRig::LinkPlace FindPlace(const glm::mat4& transform)
        {
            // The second column is where the Y axis of the link points.
            return TankRig::LinkPlace{.position = glm::vec3(transform[3]),
                                      .angle = std::atan2(transform[1].z, transform[1].y)};
        }

        // The length of a link is the distance between two places on a straight piece of the track. Where the track bends, the
        // straight line between them is shorter.
        float FindLinkLength(const std::vector<TankRig::LinkPlace>& places)
        {
            float length = 0.0f;
            for (std::size_t index = 1; index < places.size(); ++index)
                length = std::max(length, glm::distance(places[index - 1].position, places[index].position));

            return length;
        }

        void PoseTrack(const TankRig::Track& track, float distance, std::vector<glm::mat4>& nodeTransforms)
        {
            const auto count = static_cast<float>(track.places.size());
            const float steps = distance / track.linkLength;
            const float stepsInCircle = steps - std::floor(steps / count) * count; // From 0 to count

            const auto fullSteps = static_cast<std::size_t>(stepsInCircle);
            const float partOfStep = stepsInCircle - static_cast<float>(fullSteps);
            for (std::size_t index = 0; index < track.links.size(); ++index)
            {
                const TankRig::LinkPlace& from = track.places[(index + fullSteps) % track.places.size()];
                const TankRig::LinkPlace& to = track.places[(index + fullSteps + 1) % track.places.size()];

                const glm::vec3 position = glm::mix(from.position, to.position, partOfStep);
                const float angle = from.angle + Core::CalculateTurn(from.angle, to.angle) * partOfStep;
                nodeTransforms[track.links[index]] =
                    glm::rotate(glm::translate(glm::mat4(1.0f), position), angle, AxleDirection);
            }
        }
    }

    std::expected<TankRig, std::string> CreateTankRig(const Renderer::ModelData& model)
    {
        TankRig rig;
        for (std::size_t node = 0; node < model.nodes.size(); ++node)
        {
            const Renderer::ModelNode& description = model.nodes[node];
            rig.restTransforms.push_back(description.transform);

            for (std::size_t side = 0; side < SideCount; ++side)
                if (description.name.starts_with(std::format("Wheel{}", SideNames[side])) && description.mesh.has_value())
                    rig.wheels.push_back(
                        TankRig::Wheel{.node = node, .side = side, .radius = FindRadius(model.meshes[*description.mesh])});
        }

        for (std::size_t side = 0; side < SideCount; ++side)
        {
            TankRig::Track& track = rig.tracks[side];

            // The file may list the nodes in any order, so the links are looked for by their numbers.
            while (true)
            {
                const std::string name = std::format("Link{}{}", SideNames[side], track.links.size() + 1);
                const auto found = std::ranges::find(model.nodes, name, &Renderer::ModelNode::name);
                if (found == model.nodes.end())
                    break;

                track.links.push_back(static_cast<std::size_t>(found - model.nodes.begin()));
                track.places.push_back(FindPlace(found->transform));
            }

            track.linkLength = FindLinkLength(track.places);
            if (track.linkLength <= 0.0f)
                return std::unexpected(std::format("The model of the tank has no track on the side \"{}\"", SideNames[side]));
        }

        const bool hasGoodWheels =
            !rig.wheels.empty() && std::ranges::all_of(rig.wheels, [](const auto& wheel) { return wheel.radius > 0.0f; });
        if (!hasGoodWheels)
            return std::unexpected("The model of the tank has no wheels");

        return rig;
    }

    void PoseTank(const TankRig& rig, const std::array<float, SideCount>& distances, std::vector<glm::mat4>& nodeTransforms)
    {
        nodeTransforms = rig.restTransforms;

        // Forward is -Z: the upper side of a wheel moves there, which is a negative turn around the X axis.
        for (const TankRig::Wheel& wheel : rig.wheels)
            nodeTransforms[wheel.node] =
                glm::rotate(nodeTransforms[wheel.node], -distances[wheel.side] / wheel.radius, AxleDirection);

        for (std::size_t side = 0; side < SideCount; ++side)
            PoseTrack(rig.tracks[side], distances[side], nodeTransforms);
    }

    void PoseTanks(entt::registry& registry, float interpolationFactor)
    {
        for (const auto [entity, rig, tracks, pose] : registry.view<const TankRig, const TankTracks, World::Pose>().each())
        {
            std::array<float, SideCount> distances{};
            for (std::size_t side = 0; side < SideCount; ++side)
                distances[side] = glm::mix(tracks.previousDistances[side], tracks.distances[side], interpolationFactor);

            PoseTank(rig, distances, pose.nodeTransforms);
        }
    }
}
