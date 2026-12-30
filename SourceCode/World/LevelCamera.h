#pragma once

#include "Renderer/Camera.h"

#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::World
{
    // The part of the world where tanks can drive: a rectangle around the origin. In meters.
    struct LevelSize
    {
        float width = 0.0f; // Along X, from left to right on the screen
        float depth = 0.0f; // Along Z, from the bottom to the top
    };

    // How a level is seen. The same on every level.
    struct ViewSettings
    {
        // How many meters of the ground the middle row of a 16:9 picture shows.
        float visibleWidth = 46.0f;

        // The angle between the ground and the direction of the camera: at 90 degrees it would look straight down.
        float tilt = glm::radians(60.0f);

        // The camera comes closer to its target by two thirds in this time, in seconds.
        float followTime = 0.15f;

        // How many meters of the landscape behind the edge of the level are shown.
        float visibleBorder = 4.0f;
    };

    // From the camera of the game to the point it looks at, in meters.
    [[nodiscard]] float CalculateViewDistance(const ViewSettings& settings);

    // Looks at a point of the ground in the direction of the game, from any distance. The aspect ratio is width / height.
    [[nodiscard]] Renderer::Camera CreateLevelView(const ViewSettings& settings, const glm::vec3& target, float distance,
                                                   float aspectRatio);

    // Looks straight down at the whole level, for a picture of it. Up in the picture is -Z.
    [[nodiscard]] Renderer::Camera CreateOverviewCamera(LevelSize levelSize, float aspectRatio);

    // Looks at the level from above, always in the same direction, follows a point on the ground softly and stops at the
    // edge of the level. If the whole level fits into the picture, the camera stands still in the middle.
    //
    // The aspect ratio of the picture is width / height. Every picture shows at least what a 16:9 one shows: a wider one
    // shows more at the sides, a narrower one more at the top and the bottom.
    class LevelCamera
    {
    public:
        LevelCamera(const ViewSettings& settings, LevelSize levelSize) noexcept;

        // Jumps to the point, for the start of a level.
        void Reset(const glm::vec3& point, float aspectRatio);

        // Follows the point for one tick.
        void Update(const glm::vec3& point, float aspectRatio, float seconds);

        // Moves the camera like a passenger in a car that hits something: it drifts on, a little past the point that it
        // follows, and softly comes back. Takes the velocity that the car has lost in the blow, in meters per second.
        void Push(const glm::vec3& lostVelocity);

        // The factor says how much of the time between the last two ticks has passed, see Core::FixedTimestep.
        [[nodiscard]] Renderer::Camera GetCamera(float aspectRatio, float interpolationFactor) const;

    private:
        // The nearest point to the given one that the camera may look at.
        [[nodiscard]] glm::vec3 LimitToLevel(const glm::vec3& point, float aspectRatio) const;

        ViewSettings m_settings;
        LevelSize m_levelSize;

        // The points on the ground in the middle of the picture after the last two ticks.
        glm::vec3 m_previousTarget{0.0f};
        glm::vec3 m_target{0.0f};

        // How far a blow has thrown the camera from there. It may look a little over the edge of the level.
        glm::vec3 m_push{0.0f};
        glm::vec3 m_previousThrow{0.0f};
        glm::vec3 m_throw{0.0f};
        glm::vec3 m_throwSpeed{0.0f}; // In meters per second
    };
}
