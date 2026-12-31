#pragma once

#include "Gameplay/DrivingMap.h"
#include "Gameplay/Props.h"
#include "Gameplay/TankDriving.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A part of a way where two tanks have no room beside each other: a bridge, a gate or a long lane.
    struct Passage
    {
        glm::vec2 start{0.0f}; // Where the tank enters it
        glm::vec2 end{0.0f};
        std::optional<std::size_t> bridge; // The number of the bridge
    };

    struct PassageAhead
    {
        Passage passage;
        float distance = 0.0f; // To its beginning along the way, 0 inside
    };

    // How a tank looks to the others that drive around it. Lengths are in meters, along X and Z.
    struct TankInTraffic
    {
        entt::entity tank = entt::null;
        glm::vec2 place{0.0f};
        float heading = 0.0f;
        float speed = 0.0f;                  // Negative when it drives backwards
        bool isOnWay = false;                // Drives by itself, so it can give way. A player never does
        bool isParked = false;               // Stands and wants to go nowhere
        bool isWaiting = false;              // Stands until a bridge is free
        std::optional<PassageAhead> passage; // On its way, see SharePassages()
    };

    [[nodiscard]] std::vector<TankInTraffic> CollectTraffic(const entt::registry& registry);

    // The ground under a tank, for a DrivingMap.
    [[nodiscard]] FootprintPart CreateFootprint(const TankInTraffic& tank);

    // One of two tanks has to give way, and always the same one. Everybody gives way to a player.
    [[nodiscard]] bool GivesWay(const TankInTraffic& tank, const TankInTraffic& other);

    // Where a tank drives in the next moments. The speed is a share of the full one in this direction.
    struct Course
    {
        glm::vec2 direction{0.0f, -1.0f}; // The length is 1
        float speedShare = 0.0f;
        bool isBackwards = false; // The rear is in front
    };

    // The wanted course if nobody is in the way. Otherwise the one that is most like it and does not end at another tank:
    // the function looks at some seconds of many of them. Tanks that meet both turn to the right. If nothing else helps,
    // a tank stops or drives backwards.
    //
    // The last turn is the angle between both courses in the last tick. The function changes it: without a memory a tank
    // could go left and right in turn.
    [[nodiscard]] Course ChooseCourse(const TankInTraffic& tank, const Course& wanted, const TankHandling& handling,
                                      std::span<const TankInTraffic> traffic, const DrivingMap& map, float& lastTurn);

    // A component: the tank may drive through. Only one at a time is on a bridge. In other narrow places several may drive
    // behind each other, but nobody comes the other way.
    struct PassageClaim
    {
        Passage passage;
    };

    // Whether a tank that stands here leaves no room for another one to pass.
    [[nodiscard]] bool IsNarrowPlace(const DrivingMap& map, glm::vec2 place, glm::vec2 direction);

    // The first passage on the way of a tank, if it is near. A way that only touches the end of a bridge does not cross it.
    [[nodiscard]] std::optional<PassageAhead> FindPassageAhead(std::span<const glm::vec2> way,
                                                               std::span<const World::Bridge> bridges, const DrivingMap& map);

    // Gives free passages to the tanks that want to drive through, first to those that wait longest, and takes back those
    // that they have left behind. Also a player occupies a bridge, but needs no claim. Writes into the traffic what every tank
    // has ahead.
    void SharePassages(entt::registry& registry, std::span<TankInTraffic> traffic, std::span<const World::Bridge> bridges,
                       const DrivingMap& map);
}
