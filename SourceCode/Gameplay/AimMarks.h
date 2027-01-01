#pragma once

#include "Renderer/Camera.h"
#include "Renderer/Mark.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // The barrel of a tank as the player sees it.
    struct BarrelView
    {
        // On the axis of the turret, at the height of the barrel.
        glm::vec3 position{0.0f};

        float heading = 0.0f;
        float muzzleDistance = 0.0f; // From the position to the end of the barrel
    };

    struct AimLook
    {
        float size = 1.0f;

        // 1 right after a shot and 0 when the gun is loaded: the cross jumps apart, turns pale and closes again. The line is
        // gone for a moment, so that it does not cross the flash.
        float reloading = 0.0f;

        float lockShare = 0.0f; // See TargetLock. At 1 the cross is red
    };

    // Adds the aim of a player: a cross at the point under the mouse, which faces the screen, and a dotted line that shows
    // where the barrel points now and ends as far away as the aim, at the same height. While the turret turns, the line comes
    // closer to the cross.
    //
    // Everything has an edge, so that it is seen on snow and sand, too. The one of the red cross is white: enemies are red.
    void AddAimMarks(const glm::vec3& aimPoint, const BarrelView& barrel, const AimLook& look, const Renderer::Camera& camera,
                     std::vector<Renderer::Mark>& marks);

    // A box around an enemy, without the barrel.
    struct TargetBox
    {
        glm::vec3 position{0.0f}; // On the ground, below the middle
        float heading = 0.0f;
        glm::vec3 size{0.0f};
    };

    // The middle of the upper side of the frame that the corners make around an enemy.
    [[nodiscard]] glm::vec3 FindFrameTop(const TargetBox& target, const Renderer::Camera& camera);

    // Adds four red corners around an enemy that a shell would hit now. They close around it while the share grows to 1.
    void AddTargetCorners(const TargetBox& target, float lockShare, const Renderer::Camera& camera,
                          std::vector<Renderer::Mark>& marks);

    // Adds a slanting cross at the aim: a shell of the player has hit an enemy. It is larger, red and stays longer if the
    // enemy is destroyed. The age is in seconds.
    void AddHitCross(const glm::vec3& aimPoint, float size, float age, bool isDestroyed, const Renderer::Camera& camera,
                     std::vector<Renderer::Mark>& marks);
}
