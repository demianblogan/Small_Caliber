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

namespace SmallCaliber::Gameplay
{
    namespace
    {
        bool IsMeant(const Mission& mission, EnemyKind kind)
        {
            return !mission.enemy.has_value() || *mission.enemy == kind;
        }

        int CountEnemies(const Mission& mission, const entt::registry& registry)
        {
            int count = 0;
            for (const auto [tank, enemy] : registry.view<const Enemy>().each())
                if (IsMeant(mission, enemy.kind))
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

    std::vector<MissionState> StartMissions(std::span<const Mission> missions, std::span<const EnemyPlace> enemies)
    {
        std::vector<MissionState> states;
        for (const Mission& mission : missions)
        {
            MissionState& state = states.emplace_back();
            state.title = mission.title;
            state.isAdditional = mission.isAdditional;
            state.isHidden = mission.isHidden;
            if (mission.kind == MissionKind::DestroyEnemies)
                state.total = static_cast<int>(
                    std::ranges::count_if(enemies, [&](const EnemyPlace& enemy) { return IsMeant(mission, enemy.kind); }));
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
                switch (mission.kind)
                {
                    case MissionKind::DestroyEnemies:
                        state.count = std::clamp(state.total - CountEnemies(mission, registry), 0, state.total);
                        isDone = state.count == state.total;
                        break;
                    case MissionKind::ReachPlace:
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
