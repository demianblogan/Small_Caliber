#include "Gameplay/TankStance.h"

#include "Gameplay/TankDriving.h"

#include <glm/vec2.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        constexpr std::size_t PointsPerTrack = 9;

        // A point of a track that lies on the ground, in the axes of the tank.
        struct TrackPoint
        {
            glm::vec2 place{0.0f}; // To the right and backwards
            float groundHeight = 0.0f;
        };

        struct GroundUnderTank
        {
            std::array<TrackPoint, PointsPerTrack * SideCount> points;
            float waterDepth = 0.0f; // On average, in meters
        };

        GroundUnderTank ReadGround(const TankRig& rig, const World::Placement& placement, const World::GroundMap& ground)
        {
            // On the ground: X and Z. At the heading 0 the tank points to -Z.
            const glm::vec2 position(placement.position.x, placement.position.z);
            const glm::vec2 backwards(std::sin(placement.heading), std::cos(placement.heading));
            const glm::vec2 right(backwards.y, -backwards.x);

            GroundUnderTank result;
            for (std::size_t index = 0; index < result.points.size(); ++index)
            {
                const TankRig::Contact& contact = rig.tracks[index / PointsPerTrack].contact;
                const float share = static_cast<float>(index % PointsPerTrack) / static_cast<float>(PointsPerTrack - 1);
                const glm::vec2 offset(contact.middle.x, contact.middle.y + (share - 0.5f) * contact.size.y);
                const glm::vec2 place = position + right * offset.x + backwards * offset.y;
                result.points[index] = TrackPoint{.place = offset, .groundHeight = ground.ReadDrivingHeight(place)};
                result.waterDepth += ground.ReadWaterDepth(place) / static_cast<float>(result.points.size());
            }

            return result;
        }

        // The plane that fits best to the ground under both tracks.
        World::Lean FindLean(const std::array<TrackPoint, PointsPerTrack * SideCount>& points)
        {
            // The ends of the tracks may press this far into a bank, in meters. Grass and water hide it.
            constexpr float MaxOverlap = 0.05f;

            constexpr auto Count = static_cast<float>(PointsPerTrack * SideCount);
            glm::vec2 middle(0.0f);
            float height = 0.0f;
            for (const TrackPoint& point : points)
            {
                middle += point.place / Count;
                height += point.groundHeight / Count;
            }

            // The points form a rectangle, so both slopes can be found by themselves.
            glm::vec2 sums(0.0f);
            glm::vec2 squares(0.0f);
            for (const TrackPoint& point : points)
            {
                const glm::vec2 way = point.place - middle;
                sums += way * (point.groundHeight - height);
                squares += way * way;
            }
            const glm::vec2 slope = sums / squares;

            const float heightAtOrigin = height - slope.x * middle.x - slope.y * middle.y;
            float overlap = 0.0f;
            for (const TrackPoint& point : points)
                overlap =
                    std::max(overlap, point.groundHeight - heightAtOrigin - slope.x * point.place.x - slope.y * point.place.y);

            return World::Lean{
                .height = heightAtOrigin + std::max(overlap - MaxOverlap, 0.0f),
                .pitch = -std::atan(slope.y),
                .roll = std::atan(slope.x),
            };
        }
    }

    void PutTanksOnGround(entt::registry& registry, const World::GroundMap& ground)
    {
        constexpr float SlowingDepth = 0.15f; // Of the water, in meters. From there on a tank does not get slower
        constexpr float SlowSpeedShare = 0.85f;

        const auto tanks = registry.view<World::Stance, TankDrive, const TankRig, const World::Placement>();
        for (const auto [entity, stance, drive, rig, placement] : tanks.each())
        {
            const GroundUnderTank below = ReadGround(rig, placement, ground);
            stance.previousLean = stance.lean;
            stance.lean = FindLean(below.points);
            drive.groundSpeedShare = 1.0f - (1.0f - SlowSpeedShare) * std::min(below.waterDepth / SlowingDepth, 1.0f);
        }
    }

    World::Lean CalculateTankLean(const TankRig& rig, const World::Placement& placement, const World::GroundMap& ground)
    {
        return FindLean(ReadGround(rig, placement, ground).points);
    }
}
