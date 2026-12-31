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
    // How a tank looks to the others that drive around it. Lengths are in meters, along X and Z.
    struct TankInTraffic
    {
        entt::entity tank = entt::null;
        glm::vec2 place{0.0f};
        float heading = 0.0f;
        float speed = 0.0f;     // Negative when it drives backwards
        bool isOnWay = false;   // Drives by itself, so it can give way. A player never does
        bool isParked = false;  // Stands and wants to go nowhere
        bool isWaiting = false; // Stands until a bridge is free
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

    // A component: the bridge belongs to this tank until it is on the other side. There is only room for one.
    struct BridgeClaim
    {
        std::size_t bridge = 0;
    };

    struct BridgeAhead
    {
        std::size_t bridge = 0;
        float distance = 0.0f; // To its beginning along the way, 0 on it
    };

    // The first bridge on the way of a tank, if it is near. A way that only touches its ends does not cross it, but who has a
    // claim already keeps it.
    [[nodiscard]] std::optional<BridgeAhead> FindBridgeAhead(std::span<const glm::vec2> way,
                                                             std::span<const World::Bridge> bridges, bool hasClaim);

    // Gives every free bridge to the tank that waits longest for it, or else to the nearest one, and takes back those that
    // were crossed. Also a player occupies a bridge, but needs no claim.
    void ShareBridges(entt::registry& registry, std::span<const TankInTraffic> traffic,
                      std::span<const World::Bridge> bridges);
}
