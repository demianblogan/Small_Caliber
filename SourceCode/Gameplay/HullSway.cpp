#include "Gameplay/HullSway.h"

#include <algorithm>
#include <numbers>

namespace SmallCaliber::Gameplay
{
    namespace
    {
        // Moves one of the two angles by a tick. The hull swings around the target, which is the angle at which it would come
        // to rest if the tank went on accelerating like this.
        void MoveSpring(float& angle, float& speed, float target, const TankHandling& handling, float seconds)
        {
            const float frequency = handling.swayFrequency * 2.0f * std::numbers::pi_v<float>; // In radians per second
            speed += ((target - angle) * frequency - speed * 2.0f * handling.swayDamping) * frequency * seconds;
            angle += speed * seconds;
        }
    }

    void SwayHulls(entt::registry& registry, float seconds)
    {
        // In radians for every meter per second squared.
        constexpr float PitchStrength = 0.0023f;
        constexpr float RollStrength = 0.0016f;

        // A wall stops a tank within one tick. Without a limit the hull would turn over.
        constexpr float MaxAcceleration = 40.0f;

        for (const auto [entity, sway, tracks, drive] : registry.view<HullSway, const TankTracks, const TankDrive>().each())
        {
            const TrackMovement movement = CalculateMovement(tracks, seconds);
            const float acceleration =
                std::clamp((movement.speed - sway.previousSpeed) / seconds, -MaxAcceleration, MaxAcceleration);
            sway.previousSpeed = movement.speed;
            sway.previousTilt = sway.tilt;

            // Counter-clockwise the hull leans to the right, which is a negative turn around the axis to the rear.
            const float sidewaysAcceleration = -movement.turnSpeed * movement.speed;
            MoveSpring(sway.tilt.pitch, sway.tiltSpeed.pitch, acceleration * PitchStrength * drive.handling.pitchSway,
                       drive.handling, seconds);
            MoveSpring(sway.tilt.roll, sway.tiltSpeed.roll, sidewaysAcceleration * RollStrength * drive.handling.rollSway,
                       drive.handling, seconds);
        }
    }
}
