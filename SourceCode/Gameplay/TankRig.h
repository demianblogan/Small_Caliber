#pragma once

#include "Renderer/ModelData.h"

#include <entt/entity/registry.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <string>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // Numbers of the two sides of a tank in arrays.
    inline constexpr std::size_t LeftSide = 0;
    inline constexpr std::size_t RightSide = 1;
    inline constexpr std::size_t SideCount = 2;

    // A component: how far the tracks have run since the tank was created, in meters. In a turn, one side runs farther than
    // the other; when the tank turns in place, they run against each other.
    struct TankTracks
    {
        // From the middle of the tank to the middle of a track.
        float distanceFromMiddle = 1.0f;

        std::array<float, SideCount> distances{};
        std::array<float, SideCount> previousDistances{}; // One tick earlier
    };

    // A component: which nodes of the model move and how. Found by their names, see Documentation/ART_DIRECTION.md.
    struct TankRig
    {
        struct Wheel
        {
            std::size_t node = 0;
            std::size_t side = LeftSide;
            float radius = 1.0f;
        };

        // A place where a link of a track lies when the tank stands still.
        struct LinkPlace
        {
            glm::vec3 position{0.0f};
            float angle = 0.0f; // Around the X axis
        };

        // Where a track lies on the ground when the tank stands at the origin, in meters: to the right and backwards from the
        // middle of the tank.
        struct Contact
        {
            glm::vec2 middle{0.0f};
            glm::vec2 size{0.0f}; // The width and the length
        };

        // The links and their places have the same order: when the tank drives forward, a link moves to the next place.
        struct Track
        {
            std::vector<std::size_t> links;
            std::vector<LinkPlace> places;
            float linkLength = 1.0f;
            Contact contact;
        };

        std::vector<glm::mat4> restTransforms; // Of all nodes, relative to their parents
        std::vector<Wheel> wheels;
        std::array<Track, SideCount> tracks;

        // How much ground the hull covers, along X and along Z. The barrel does not count.
        glm::vec2 hullSize{0.0f};

        std::size_t turret = 0;

        // The end of the barrel, where shells come out: above the ground and from the axis of the turret.
        float muzzleHeight = 0.0f;
        float muzzleDistance = 0.0f;
    };

    // Returns a message if the model is not a tank.
    [[nodiscard]] std::expected<TankRig, std::string> CreateTankRig(const Renderer::ModelData& model);

    // Turns the wheels and moves the links for this way of the tracks, and turns the turret by this angle from the front of
    // the hull, counter-clockwise. Writes the matrices of all nodes.
    void PoseTank(const TankRig& rig, const std::array<float, SideCount>& distances, float turretTurn,
                  std::vector<glm::mat4>& nodeTransforms);

    // Poses every tank for the picture. The factor says how much of the time between the last two ticks has passed, see
    // Core::FixedTimestep.
    void PoseTanks(entt::registry& registry, float interpolationFactor);
}
