#pragma once

#include "Gameplay/Level.h"
#include "Gameplay/Plants.h"
#include "Gameplay/Props.h"
#include "World/GroundMap.h"

#include <cstddef>
#include <span>
#include <vector>

namespace SmallCaliber::Gameplay
{
    // What has grown in the groves of a level.
    struct GroveContents
    {
        std::vector<PlantPlace> plants;
        std::vector<PropPlace> props; // Rocks

        // For each of them the number of its grove.
        std::vector<std::size_t> grovesOfPlants;
        std::vector<std::size_t> grovesOfProps;
    };

    // Fills all groves of a level. They leave free the roads, the water, sand and bare earth, the tape at the border, the
    // places where tanks start, and everything that the designer has put there by hand; the props are those of CollectProps().
    //
    // The same grove always looks the same. If something else is moved, only the plants that are in its way disappear, and all
    // others stay where they are.
    [[nodiscard]] GroveContents GrowGroves(const Level& level, std::span<const PropPlace> props,
                                           const World::GroundMap& ground);
}
