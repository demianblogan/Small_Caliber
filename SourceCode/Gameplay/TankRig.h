#pragma once

#include "Gameplay/TankShape.h"
#include "Renderer/ModelData.h"

#include <entt/entity/registry.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <array>
#include <cstddef>
#include <expected>
#include <memory>
#include <optional>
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

    // How fast a tank has moved in the last tick.
    struct TrackMovement
    {
        std::array<float, SideCount> speeds{}; // Of the tracks, in meters per second, negative backwards
        float speed = 0.0f;                    // Of the middle of the tank
        float turnSpeed = 0.0f;                // In radians per second, counter-clockwise
    };

    [[nodiscard]] TrackMovement CalculateMovement(const TankTracks& tracks, float seconds);

    // How far the hull leans on its springs, in radians.
    struct HullTilt
    {
        float pitch = 0.0f; // Above 0 the front is up
        float roll = 0.0f;  // Above 0 the right side is up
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

            // The ends of the whole track, which rises from the ground to the first and to the last wheel. In meters
            // backwards from the middle of the tank, so the one of the front is below 0.
            float front = 0.0f;
            float rear = 0.0f;
        };

        std::vector<glm::mat4> restTransforms; // Of all nodes, relative to their parents
        std::vector<Wheel> wheels;
        std::array<Track, SideCount> tracks;

        // How much ground the hull covers, along X and along Z. The barrel does not count.
        glm::vec2 hullSize{0.0f};

        std::size_t hull = 0;
        std::size_t turret = 0;
        std::size_t barrel = 0;

        // The end of the barrel, where shells come out: above the ground and from the axis of the turret.
        float muzzleHeight = 0.0f;
        float muzzleDistance = 0.0f;

        // The end of the exhaust pipe: to the right, up and backwards from the middle of the tank on the ground. The model has
        // no node for it, so whoever loads the model has to know it.
        glm::vec3 exhaust{0.0f};

        // Parts that only some models have: those that fly off when the tank is hit, and the room of the crew, which is seen
        // when the turret is gone.
        std::optional<std::size_t> spareWheel;
        std::optional<std::size_t> canister;
        std::optional<std::size_t> antenna;
        std::optional<std::size_t> hatch;
        std::optional<std::size_t> inside;

        std::shared_ptr<const TankShape> shape; // The same for all tanks with this model
    };

    // Returns a message if the model is not a tank.
    [[nodiscard]] std::expected<TankRig, std::string> CreateTankRig(const Renderer::ModelData& model);

    // Turns the wheels and moves the links for this way of the tracks, and turns the turret by this angle from the front of
    // the hull, counter-clockwise. The hull leans together with the turret, the wheels and tracks stay on the ground. The
    // barrel is this many meters behind its place. Writes the matrices of all nodes.
    void PoseTank(const TankRig& rig, const std::array<float, SideCount>& distances, float turretTurn, const HullTilt& tilt,
                  float barrelShift, std::vector<glm::mat4>& nodeTransforms);

    // Poses every tank for the picture. The factor says how much of the time between the last two ticks has passed, see
    // Core::FixedTimestep.
    void PoseTanks(entt::registry& registry, float interpolationFactor);
}
