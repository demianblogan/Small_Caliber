#include "Gameplay/Missions.h"

#include "Gameplay/Enemy.h"
#include "Gameplay/Player.h"
#include "World/Components.h"

#include <glm/geometric.hpp>
#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cassert>
#include <cstddef>
#include <iterator>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        bool IsMeant(const Mission& mission, std::optional<int> id)
        {
            return !mission.targets.has_value() || (id.has_value() && std::ranges::contains(*mission.targets, *id));
        }

        int CountTargets(const Mission& mission, const entt::registry& registry)
        {
            int count = 0;
            for (const auto [tank, enemy] : registry.view<const Enemy>().each())
                if (IsMeant(mission, enemy.id))
                    ++count;

            return count;
        }

        bool IsPlayerThere(const Mission& mission, const entt::registry& registry)
        {
            for (const auto [tank, player, placement] : registry.view<const Player, const World::Placement>().each())
                if (glm::distance(glm::vec2(placement.position.x, placement.position.z), mission.place) <= mission.radius)
                    return true;

            return false;
        }
    }

    bool IsFinished(const Mission& mission, const LevelTexts& texts)
    {
        const bool hasTargets = !mission.targets.has_value() || !mission.targets->empty();

        return mission.type.has_value() && hasTargets && texts.contains(mission.text);
    }

    std::vector<Mission> CollectFinishedMissions(const Level& level)
    {
        std::vector<Mission> missions;
        std::ranges::copy_if(level.missions, std::back_inserter(missions),
                             [&level](const Mission& mission) { return IsFinished(mission, level.texts); });

        return missions;
    }

    std::vector<MissionState> StartMissions(std::span<const Mission> missions, std::span<const EnemyPlace> enemies,
                                            const LevelTexts& texts)
    {
        std::vector<MissionState> states;
        for (const Mission& mission : missions)
        {
            assert(IsFinished(mission, texts));

            MissionState& state = states.emplace_back();
            state.title = texts.at(mission.text);
            state.isAdditional = mission.isAdditional;
            state.isHidden = mission.isHidden;
            if (mission.type == MissionType::DestroyTargets)
                state.total = static_cast<int>(
                    std::ranges::count_if(enemies, [&](const EnemyPlace& enemy) { return IsMeant(mission, enemy.id); }));
        }

        return states;
    }

    void UpdateMissions(std::span<const Mission> missions, const entt::registry& registry, std::span<MissionState> states)
    {
        assert(missions.size() == states.size());

        // Whether all missions so far are done: the main ones and the additional ones.
        std::array<bool, 2> areDone{true, true};
        for (std::size_t index = 0; index < missions.size(); ++index)
        {
            const Mission& mission = missions[index];
            MissionState& state = states[index];
            bool& isTurn = areDone[mission.isAdditional ? 1 : 0];
            if (isTurn)
                state.isHidden = false;

            if (state.result == MissionResult::Open)
            {
                bool isDone = false;
                switch (*mission.type)
                {
                    case MissionType::DestroyTargets:
                        state.count = std::clamp(state.total - CountTargets(mission, registry), 0, state.total);
                        isDone = state.count == state.total;
                        break;
                    case MissionType::ReachPlace:
                        state.isReachable = isTurn || (mission.isAdditional && !mission.isHidden);
                        isDone = state.isReachable && IsPlayerThere(mission, registry);
                        break;
                }
                if (isDone)
                    state.result = MissionResult::Done;
            }

            isTurn = isTurn && state.result == MissionResult::Done;
        }
    }
}
