#include "Gameplay/TrackPrints.h"

#include "Gameplay/TankRig.h"
#include "World/Components.h"

#include <glm/vec2.hpp>

#include <cmath>
#include <cstddef>

namespace SmallCaliber::Gameplay
{
    void AddTrackPrints(const entt::registry& registry, std::vector<Renderer::TrackPrint>& prints)
    {
        for (const auto [entity, rig, tracks, placement, previous] :
             registry.view<const TankRig, const TankTracks, const World::Placement, const World::PreviousPlacement>().each())
        {
            if (placement.position == previous.position && placement.heading == previous.heading)
                continue;

            // On the ground: X and Z. At the heading 0 the tank points to -Z.
            const glm::vec2 position(placement.position.x, placement.position.z);
            const glm::vec2 forward(-std::sin(placement.heading), -std::cos(placement.heading));
            const glm::vec2 right(-forward.y, forward.x);

            for (std::size_t side = 0; side < SideCount; ++side)
            {
                const TankRig::Contact& contact = rig.tracks[side].contact;
                const bool isForward = tracks.distances[side] >= tracks.previousDistances[side];
                prints.push_back(Renderer::TrackPrint{
                    .middle = position + right * contact.middle.x - forward * contact.middle.y,
                    .forward = forward,
                    .halfWidth = contact.size.x * 0.5f,
                    .halfLength = contact.size.y * 0.5f,
                    .distance = tracks.distances[side],
                    .direction = isForward ? 1.0f : -1.0f,
                });
            }
        }
    }
}
