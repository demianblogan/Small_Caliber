#include "Gameplay/DrivingObstacle.h"

#include "Gameplay/Breakables.h"
#include "Gameplay/PlantMotion.h"

#include <utility>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        bool IsStanding(const entt::registry& registry, entt::entity thing)
        {
            if (const Plant* plant = registry.try_get<const Plant>(thing); plant != nullptr)
                return !plant->isFelled;
            if (const Breakable* breakable = registry.try_get<const Breakable>(thing); breakable != nullptr)
                return !IsBroken(*breakable);

            return true;
        }
    }

    void UpdateDrivingMap(entt::registry& registry, DrivingMap& map)
    {
        for (const auto [thing, obstacle] : registry.view<DrivingObstacle>().each())
        {
            const bool isStanding = !obstacle.isGone && IsStanding(registry, thing);
            if (!isStanding || !obstacle.movedShapes.empty())
                TakeOffMap(obstacle, map);
            if (!obstacle.movedShapes.empty())
                obstacle.shapes = std::exchange(obstacle.movedShapes, {});
            if (!isStanding || obstacle.isOnMap)
                continue;

            for (const FootprintPart& shape : obstacle.shapes)
                map.Add(obstacle.hindrance, shape);
            obstacle.isOnMap = true;
        }
    }

    void TakeOffMap(DrivingObstacle& obstacle, DrivingMap& map)
    {
        if (!obstacle.isOnMap)
            return;

        for (const FootprintPart& shape : obstacle.shapes)
            map.Remove(obstacle.hindrance, shape);
        obstacle.isOnMap = false;
    }
}
