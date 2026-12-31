#pragma once

#include "Gameplay/DrivingMap.h"
#include "Gameplay/WaySearch.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // A component: the tank drives by itself to a place, X and Z, and loses the component when it is there. If nothing leads
    // to the place, it stops as near to it as it can get.
    struct WayDriving
    {
        glm::vec2 goal{0.0f};
        bool isPassing = false; // The tank will drive on from there, so it does not brake

        // Found by SteerAlongWays(), again when something on the level has changed or the tank was pushed off.
        Way way;
        float passedLength = 0.0f; // Of the way
        bool isSearchNeeded = true;
        float timeSinceSearch = 0.0f; // In seconds
        std::uint32_t mapVersion = 0; // Of the search
        bool isBlockedByTank = false; // A tank that stands on the only way. This one waits in front of it
        float arrivalDistance = 0.0f; // From the end of the way, more if another tank stands there
        float waitedTime = 0.0f;      // There, in seconds

        std::optional<glm::vec2> waitingPlace; // Until a passage is free
        float passageTime = 0.0f;              // Waited for it, in seconds

        // To get free again, see SteerAlongWays().
        glm::vec2 restPlace{0.0f}; // Where the tank has hardly moved since
        float restTime = 0.0f;
        float retreatTime = 0.0f; // For so long it still tries to get free
        glm::vec2 retreatPlace{0.0f};
        std::size_t attempt = 0;    // How often it has tried there in vain
        bool isAvoidingAll = false; // The next search also goes around tanks that are on their way

        float lastTurn = 0.0f; // See ChooseCourse()
    };

    // The points of a way that still lie ahead after so many meters.
    [[nodiscard]] std::vector<glm::vec2> CollectRest(const Way& way, float passedLength);

    // Gives the order to every tank with WayDriving where to drive in this tick. Called before DriveTanks().
    //
    // A tank always drives to a point some meters ahead on its way. So it cuts the corners and drives in arcs, but only where
    // the ground allows it. It turns its front to the way even if the goal is behind it, and brakes in time.
    //
    // It drives around tanks that stand and gets out of the way of those that move, see ChooseCourse(). Only one tank at a
    // time is on a bridge, and nobody drives into a narrow place while others come out of it, see SharePassages(). A tank that
    // does not get ahead for some seconds drives back a little, or forward if that does not help, and looks for another way.
    void SteerAlongWays(entt::registry& registry, const DrivingMap& map, std::span<const World::Bridge> bridges,
                        float seconds);
}
