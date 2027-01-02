#include "Editor/MissionChanges.h"

#include "Editor/LevelChanges.h"
#include "Gameplay/Props.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cassert>

namespace SmallCaliber::Editor
{
    using Gameplay::EnemyPlace;
    using Gameplay::Level;
    using Gameplay::Mission;
    using Gameplay::MissionType;

    void SetMissionType(Mission& mission, MissionType type, glm::vec2 place)
    {
        if (mission.type == type)
            return;

        mission =
            Mission{.type = type, .text = mission.text, .isAdditional = mission.isAdditional, .isHidden = mission.isHidden};
        if (type == MissionType::ReachPlace)
            mission.place = RoundPlace(place);
    }

    void ToggleTarget(Level& level, std::size_t mission, std::size_t enemy)
    {
        std::vector<int>& targets = *level.missions.at(mission).targets;
        std::optional<int>& id = level.enemies.at(enemy).id;
        if (id.has_value() && std::ranges::contains(targets, *id))
            std::erase(targets, *id);
        else
        {
            // The smallest free one, so the numbers stay short in the file.
            for (int number = 1; !id.has_value(); ++number)
                if (!std::ranges::contains(level.enemies, std::optional(number), &EnemyPlace::id))
                    id = number;
            targets.push_back(*id);
            std::ranges::sort(targets);
        }
        TidyTargets(level);
    }

    bool IsTarget(const Mission& mission, const EnemyPlace& enemy) noexcept
    {
        if (mission.type != MissionType::DestroyTargets)
            return false;

        return !mission.targets.has_value() || (enemy.id.has_value() && std::ranges::contains(*mission.targets, *enemy.id));
    }

    void TidyTargets(Level& level)
    {
        for (Mission& mission : level.missions)
            if (mission.targets.has_value())
                std::erase_if(*mission.targets, [&level](int id)
                              { return !std::ranges::contains(level.enemies, std::optional(id), &EnemyPlace::id); });

        for (EnemyPlace& enemy : level.enemies)
            if (std::ranges::none_of(level.missions, [&enemy](const Mission& mission)
                                     { return mission.targets.has_value() && IsTarget(mission, enemy); }))
                enemy.id.reset();
    }

    std::optional<glm::vec2> FindSupplyCrate(const Level& level, glm::vec2 place, float reach)
    {
        std::optional<glm::vec2> nearest;
        for (const Gameplay::PropPlace& prop : level.props)
        {
            const glm::vec2 crate(prop.x, prop.z);
            const float distance = glm::distance(crate, place);
            if (prop.kind != Gameplay::PropKind::SupplyCrate || distance > reach)
                continue;

            nearest = crate;
            reach = distance;
        }

        return nearest;
    }

    std::optional<std::size_t> FindNextMission(const std::vector<Mission>& missions, std::size_t mission,
                                               MissionDirection direction)
    {
        assert(mission < missions.size());

        // Before the first one the number becomes the largest possible one, which ends the search, too.
        const std::size_t step = direction == MissionDirection::Up ? static_cast<std::size_t>(-1) : 1;
        for (std::size_t index = mission + step; index < missions.size(); index += step)
            if (missions[index].isAdditional == missions[mission].isAdditional)
                return index;

        return std::nullopt;
    }
}
