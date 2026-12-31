#pragma once

#include "Gameplay/AimSettings.h"
#include "Renderer/Camera.h"
#include "Renderer/Mark.h"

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

    // As on the screen (sRGB).
    [[nodiscard]] glm::vec3 GetColor(AimColor color);

    // Adds the aim of a player: a figure at the point under the mouse and a line that shows where the barrel points now and
    // ends as far away as the aim, at the same height. While the turret turns, the line comes closer to the figure.
    //
    // The reloading is 1 right after a shot and 0 when the gun is loaded: the figure jumps apart, turns pale and closes again.
    // The line is gone for a moment, so that it does not cross the flash.
    //
    // Everything has a dark edge, so that it is seen on snow and sand, too.
    void AddAimMarks(const glm::vec3& aimPoint, const BarrelView& barrel, const AimSettings& settings, float reloading,
                     const Renderer::Camera& camera, std::vector<Renderer::Mark>& marks);
}
