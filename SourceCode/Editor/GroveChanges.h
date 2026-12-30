#pragma once

#include "Editor/LevelChanges.h"
#include "Gameplay/Level.h"
#include "Gameplay/LevelItems.h"
#include "World/GroundMap.h"

#include <glm/vec2.hpp>

#include <span>

namespace SmallCaliber::Editor
{
    // The grove of one stroke of the brush: an ellipse that goes from the start to the end and reaches so far around both.
    // Without a way between them it is round.
    [[nodiscard]] Gameplay::Grove CreateGroveStroke(glm::vec2 start, glm::vec2 end, float radius);

    // Returns a level that its file can hold.
    [[nodiscard]] Gameplay::Level AddGrove(const Gameplay::Level& level, const Gameplay::Grove& grove);

    // What would grow in the grove if it was added to the level: a level with these plants and rocks and nothing else. The
    // ground is the one of the level.
    [[nodiscard]] Gameplay::Level GrowNewGrove(const Gameplay::Level& level, const Gameplay::Grove& grove,
                                               const World::GroundMap& ground);

    // Puts single plants and rocks in the place of the groves among the items, where they have grown. They are the new items
    // of the result, together with those items that are no groves.
    [[nodiscard]] CopiedItems TakeGrovesApart(const Gameplay::Level& level, std::span<const Gameplay::LevelItem> items,
                                              const World::GroundMap& ground);
}
