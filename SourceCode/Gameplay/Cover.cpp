#include "Gameplay/Cover.h"

#include <glm/geometric.hpp>

#include <algorithm>

namespace SmallCaliber::Gameplay
{
    std::vector<Physics::BodyHandle> FindPassedBodies(const Physics::PhysicsWorld& physics, Physics::BodyHandle tank,
                                                      const glm::vec3& axis, const glm::vec3& direction, float way)
    {
        // In meters. A tank is 4.2 m long, so there may be 2 m between its front and the cover.
        constexpr float LongestDistance = 4.0f;
        constexpr float ThickestCover = 6.0f;

        std::vector<Physics::BodyHandle> passed{tank};
        const std::vector<Physics::Hit> nearSides = physics.FindCover(axis, axis + direction * LongestDistance);
        if (nearSides.empty())
            return passed;

        const std::vector<Physics::Hit> farSides =
            physics.FindCover(axis + direction * (LongestDistance + ThickestCover), axis);
        for (const Physics::Hit& nearSide : nearSides)
        {
            const auto farSide = std::ranges::find(farSides, nearSide.body, &Physics::Hit::body);
            if (farSide != farSides.end() && glm::dot(farSide->position - axis, direction) < way)
                passed.push_back(nearSide.body);
        }

        return passed;
    }
}
