#include "Gameplay/TankRig.h"

#include "Core/Math/Angle.h"
#include "Gameplay/HullSway.h"
#include "Gameplay/TankGun.h"
#include "Gameplay/TankTurret.h"
#include "World/Components.h"
#include "World/SceneObjects.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <ranges>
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

        // Zero if there is no hull. The middle of the tank is the middle of the rectangle, so that it turns on the spot.
        glm::vec2 FindHullSize(const Renderer::ModelData& model)
        {
            glm::vec2 halfSize(0.0f);
            const auto hull = std::ranges::find(model.nodes, "Hull", &Renderer::ModelNode::name);
            if (hull != model.nodes.end() && hull->mesh.has_value())
                for (const Renderer::Vertex& vertex : model.meshes[*hull->mesh].vertices)
                    halfSize = glm::max(halfSize, glm::abs(glm::vec2(vertex.position.x, vertex.position.z)));

            return halfSize * 2.0f;
        }

        // Returns false if a part is missing.
        bool FindTurret(const Renderer::ModelData& model, TankRig& rig)
        {
            const auto turret = std::ranges::find(model.nodes, "Turret", &Renderer::ModelNode::name);
            const auto barrel = std::ranges::find(model.nodes, "Barrel", &Renderer::ModelNode::name);
            if (turret == model.nodes.end() || barrel == model.nodes.end() || !barrel->mesh.has_value())
                return false;

            // Forward is -Z, so the end of the barrel is its smallest Z.
            float end = 0.0f;
            for (const Renderer::Vertex& vertex : model.meshes[*barrel->mesh].vertices)
                end = std::min(end, vertex.position.z);

            // The barrel is a child of the turret.
            rig.turret = static_cast<std::size_t>(turret - model.nodes.begin());
            rig.barrel = static_cast<std::size_t>(barrel - model.nodes.begin());
            rig.muzzleHeight = turret->transform[3].y + barrel->transform[3].y;
            rig.muzzleDistance = -(barrel->transform[3].z + end);

            return true;
        }

        std::optional<std::size_t> FindNode(const Renderer::ModelData& model, std::string_view name)
        {
            const auto found = std::ranges::find(model.nodes, name, &Renderer::ModelNode::name);

            return found != model.nodes.end() ? std::optional(static_cast<std::size_t>(found - model.nodes.begin()))
                                              : std::nullopt;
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

        // The links that lie on the ground and the width of one of them.
        TankRig::Contact FindContact(const TankRig::Track& track, const Renderer::MeshData& link)
        {
            constexpr float Tolerance = 0.02f; // In meters

            const auto isLower = [](const TankRig::LinkPlace& a, const TankRig::LinkPlace& b)
            { return a.position.y < b.position.y; };
            const glm::vec3 lowest = std::ranges::min_element(track.places, isLower)->position;

            float front = lowest.z;
            float rear = lowest.z;
            for (const TankRig::LinkPlace& place : track.places)
            {
                if (place.position.y > lowest.y + Tolerance)
                    continue;

                front = std::min(front, place.position.z);
                rear = std::max(rear, place.position.z);
            }

            float halfWidth = 0.0f;
            for (const Renderer::Vertex& vertex : link.vertices)
                halfWidth = std::max(halfWidth, std::abs(vertex.position.x));

            return TankRig::Contact{
                .middle = glm::vec2(lowest.x, (front + rear) * 0.5f),
                .size = glm::vec2(halfWidth * 2.0f, rear - front + track.linkLength),
            };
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

    TrackMovement CalculateMovement(const TankTracks& tracks, float seconds)
    {
        TrackMovement movement;
        for (std::size_t side = 0; side < SideCount; ++side)
            movement.speeds[side] = (tracks.distances[side] - tracks.previousDistances[side]) / seconds;
        movement.speed = (movement.speeds[LeftSide] + movement.speeds[RightSide]) * 0.5f;
        movement.turnSpeed = (movement.speeds[RightSide] - movement.speeds[LeftSide]) * 0.5f / tracks.distanceFromMiddle;

        return movement;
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

            const std::optional<std::size_t> linkMesh = model.nodes[track.links.front()].mesh;
            if (!linkMesh.has_value())
                return std::unexpected("The links of the tracks have no shape");

            track.contact = FindContact(track, model.meshes[*linkMesh]);
            const auto [front, rear] = std::ranges::minmax(
                track.places | std::views::transform([](const TankRig::LinkPlace& place) { return place.position.z; }));
            track.front = front;
            track.rear = rear;
        }

        const bool hasGoodWheels =
            !rig.wheels.empty() && std::ranges::all_of(rig.wheels, [](const auto& wheel) { return wheel.radius > 0.0f; });
        if (!hasGoodWheels)
            return std::unexpected("The model of the tank has no wheels");

        rig.hullSize = FindHullSize(model);
        if (rig.hullSize == glm::vec2(0.0f))
            return std::unexpected("The model of the tank has no hull");
        rig.hull =
            static_cast<std::size_t>(std::ranges::find(model.nodes, "Hull", &Renderer::ModelNode::name) - model.nodes.begin());

        if (!FindTurret(model, rig))
            return std::unexpected("The model of the tank has no turret with a barrel");

        rig.spareWheel = FindNode(model, "SpareWheel");
        rig.canister = FindNode(model, "Canister");
        rig.antenna = FindNode(model, "Antenna");
        rig.hatch = FindNode(model, "Hatch");
        rig.inside = FindNode(model, "Inside");
        rig.shape = std::make_shared<const TankShape>(CreateTankShape(model, rig.hull, rig.turret));

        return rig;
    }

    void PoseTank(const TankRig& rig, const std::array<float, SideCount>& distances, float turretTurn, const HullTilt& tilt,
                  float barrelShift, std::vector<glm::mat4>& nodeTransforms)
    {
        constexpr glm::vec3 VerticalAxis(0.0f, 1.0f, 0.0f);
        constexpr glm::vec3 BackwardsAxis(0.0f, 0.0f, 1.0f);

        nodeTransforms = rig.restTransforms;

        // Both are roots of the model, so both have to lean.
        const glm::mat4 lean = glm::rotate(glm::rotate(glm::mat4(1.0f), tilt.pitch, AxleDirection), tilt.roll, BackwardsAxis);
        nodeTransforms[rig.hull] = lean * nodeTransforms[rig.hull];
        nodeTransforms[rig.turret] = lean * glm::rotate(nodeTransforms[rig.turret], turretTurn, VerticalAxis);
        nodeTransforms[rig.barrel] = glm::translate(glm::mat4(1.0f), BackwardsAxis * barrelShift) * nodeTransforms[rig.barrel];
        if (rig.inside.has_value())
            nodeTransforms[*rig.inside] = glm::scale(glm::mat4(1.0f), glm::vec3(0.0f)); // The turret is above it

        // Forward is -Z: the upper side of a wheel moves there, which is a negative turn around the X axis.
        for (const TankRig::Wheel& wheel : rig.wheels)
            nodeTransforms[wheel.node] =
                glm::rotate(nodeTransforms[wheel.node], -distances[wheel.side] / wheel.radius, AxleDirection);

        for (std::size_t side = 0; side < SideCount; ++side)
            PoseTrack(rig.tracks[side], distances[side], nodeTransforms);
    }

    void PoseTanks(entt::registry& registry, float interpolationFactor)
    {
        for (const auto [entity, rig, tracks, turret, sway, gun, pose] :
             registry.view<const TankRig, const TankTracks, const TankTurret, const HullSway, const TankGun, World::Pose>()
                 .each())
        {
            std::array<float, SideCount> distances{};
            for (std::size_t side = 0; side < SideCount; ++side)
                distances[side] = glm::mix(tracks.previousDistances[side], tracks.distances[side], interpolationFactor);

            // The turret stands on the hull, which has its own heading.
            const float hullHeading = World::InterpolatePlacement(registry, entity, interpolationFactor).heading;
            const float turretTurn = InterpolateHeading(turret, interpolationFactor) - hullHeading;

            const HullTilt tilt{
                .pitch = glm::mix(sway.previousTilt.pitch, sway.tilt.pitch, interpolationFactor),
                .roll = glm::mix(sway.previousTilt.roll, sway.tilt.roll, interpolationFactor),
            };

            const float barrelShift = CalculateBarrelShift(glm::mix(gun.previousRecoil, gun.recoil, interpolationFactor));
            PoseTank(rig, distances, turretTurn, tilt, barrelShift, pose.nodeTransforms);
        }
    }
}
