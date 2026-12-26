#pragma once

#include <glm/vec3.hpp>

namespace SmallCaliber::Renderer
{
    // A straight piece of a barrier tape: red and white stripes across it, and the words "NO ENTRY" again and again. It
    // is a part of the world, so things in front hide it. Pieces that share an end look like one tape.
    //
    // Goes to the video card as it is: Tape.hlsl has a twin with the same fields.
    struct TapePiece
    {
        // The pattern repeats after this length, in meters.
        static constexpr float PatternLength = 9.0f;

        // The ends of the line in the middle of the tape. The words are read from the start to the end.
        glm::vec3 start{0.0f};
        float startPlace = 0.0f; // On the pattern, in meters
        glm::vec3 end{1.0f, 0.0f, 0.0f};
        float endPlace = 1.0f;

        // Across the tape, at a right angle to the line, with the length 1. The tape is seen from the side from which this
        // direction is up and the end is at the right.
        glm::vec3 up{0.0f, 1.0f, 0.0f};
        float halfWidth = 0.5f;

        // How far the cut at an end goes forwards on a meter upwards: 0 for a cut at a right angle, 1 or -1 where the tape
        // turns a corner. The pattern follows the cuts, so it goes around the corner without a break.
        float startSkew = 0.0f;
        float endSkew = 0.0f;

        // From 0 to 1, evenly between the ends.
        float startOpacity = 1.0f;
        float endOpacity = 1.0f;

        // The words of this piece stand on their head on the pattern (1) or not (0). Where that changes, at this place of the
        // pattern, words fade out before they arrive and come back behind it.
        float areWordsTurned = 0.0f;
        float turnPlace = -1000.0f;
        float unused[2] = {}; // The size stays a multiple of 16 bytes, which video cards read faster
    };
}
