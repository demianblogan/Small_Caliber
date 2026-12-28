#pragma once

#include <glm/vec2.hpp>

namespace SmallCaliber::Renderer
{
    // Where a track of a tank presses on the ground at one moment: a rectangle. The renderer remembers all of them on a map of
    // the level, see TrackMap. X and Y of the vectors are X and Z of the world, all lengths are in meters.
    //
    // Goes to the video card as it is: TrackPrint.hlsl has a twin with the same fields.
    struct TrackPrint
    {
        glm::vec2 middle{0.0f};
        glm::vec2 forward{0.0f, -1.0f}; // Along the track, with the length 1
        float halfWidth = 0.2f;
        float halfLength = 1.0f;

        // How far the track has run. The links lie still on the ground while the tank moves over them, so the pattern has to
        // move over the rectangle by the same way.
        float distance = 0.0f;

        // To which side the grass falls: 1 is forward, -1 is backwards.
        float direction = 1.0f;
    };
}
