#pragma once

#include "Renderer/TrackPrint.h"

#include <entt/entity/registry.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // Adds where the tracks of the tanks press on the ground after this tick. A tank that has not moved leaves nothing new.
    void AddTrackPrints(const entt::registry& registry, std::vector<Renderer::TrackPrint>& prints);
}
