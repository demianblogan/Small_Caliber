#include "Gameplay/EnemyRanges.h"

namespace SmallCaliber::Gameplay
{
    EnemyRanges ApplyConditions(const EnemyRanges& ranges, const SenseConditions& conditions)
    {
        const float sightShare = static_cast<float>(conditions.sight) / 100.0f;
        const float hearingShare = static_cast<float>(conditions.hearing) / 100.0f;

        EnemyRanges result = ranges;
        result.sightRadius *= sightShare;
        result.engineRadius *= hearingShare;
        result.shotRadius *= hearingShare;

        return result;
    }
}
