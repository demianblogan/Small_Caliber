#pragma once

#include "Gameplay/TankDriving.h"
#include "Gameplay/TankRig.h"

#include <entt/entity/registry.hpp>

namespace SmallCaliber::Gameplay
{
    // A component: the hull of a tank hangs on springs above its wheels. When the tank starts, the front rises; when it
    // brakes, the front goes down; in a fast turn the hull leans outwards. It is only seen: the tank aims and collides as if
    // its hull stood still. How far and how fast it sways is in TankHandling.
    struct HullSway
    {
        HullTilt tilt;
        HullTilt previousTilt;      // One tick earlier
        HullTilt tiltSpeed;         // In radians per second
        float previousSpeed = 0.0f; // Of the tank one tick earlier, in meters per second
    };

    // Called once per tick after MoveTanks().
    void SwayHulls(entt::registry& registry, float seconds);
}
