#include "Editor/MissionChanges.h"

#include "Editor/LevelChanges.h"

#include <cassert>

namespace SmallCaliber::Editor
{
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
