#pragma once

#include "Renderer/Camera.h"

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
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
        // How many meters of the ground the middle row of a 16:9 picture shows. The player can come nearer, but never see
        // more.
        float visibleWidth = 46.0f;
        float nearestWidth = 23.0f;

        // Two thirds of the way to another width take this time, in seconds.
        float zoomTime = 0.12f;

        // The angle between the ground and the direction of the camera: at 90 degrees it would look straight down.
        float tilt = glm::radians(60.0f);

        // The camera comes closer to its target by two thirds in this time, in seconds.
        float followTime = 0.15f;

        // How far the middle of the picture moves towards the place where the player looks, in meters at the widest view. The
        // tilted camera shows 18 m above the tank, 12.6 m below it and 23 m at the sides, so it moves down the most: a player
        // who looks there sees as far as a Scout does.
        float lookUp = 3.0f;
        float lookDown = 7.0f;
        float lookSide = 4.0f;
        float lookTime = 0.25f; // For two thirds of the way, in seconds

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

        // Comes nearer by some notches of a mouse wheel, or goes away if they are negative. Touchpads give parts of a notch.
        void Zoom(float notches) noexcept;

        // For a single button: as near as possible, or back to the widest view.
        void ToggleZoom() noexcept;

        // Jumps to the point, for the start of a level. The zoom stays as the player has chosen it.
        void Reset(const glm::vec3& point, float aspectRatio);

        // Moves the picture softly to this side of the screen, until another side is given: +X is right, +Y is up, from -1 to
        // 1. Zero brings the point back to the middle.
        void Look(const glm::vec2& side) noexcept;

        // Follows the point for one tick.
        void Update(const glm::vec3& point, float aspectRatio, float seconds);

        // Moves the camera like a passenger in a car that hits something: it drifts on, a little past the point that it
        // follows, and softly comes back. Takes the velocity that the car has lost in the blow, in meters per second.
        void Push(const glm::vec3& lostVelocity);

        // One short push in this direction along the ground, with the length 1, and back again: the recoil of a gun. It moves
        // the picture equally far with every zoom. A hit by a shell is stronger than 1.
        void Kick(const glm::vec3& direction, float strength = 1.0f);

        // The factor says how much of the time between the last two ticks has passed, see Core::FixedTimestep.
        [[nodiscard]] Renderer::Camera GetCamera(float aspectRatio, float interpolationFactor) const;

        // The same without the kick. What the player aims at must not move with it.
        [[nodiscard]] Renderer::Camera GetSteadyCamera(float aspectRatio, float interpolationFactor) const;

        // What the player would see with the widest view, whatever zoom they have chosen.
        [[nodiscard]] Renderer::Camera GetWidestView(float aspectRatio) const;

    private:
        // The settings with the width of the ground that is seen while the camera comes nearer or goes away.
        [[nodiscard]] ViewSettings GetSettingsWithWidth(float width) const noexcept;

        // The shift is added to the point in the middle of the picture.
        [[nodiscard]] Renderer::Camera CreateView(const glm::vec3& shift, float aspectRatio, float interpolationFactor) const;

        // The nearest point to the given one that the camera may look at.
        [[nodiscard]] glm::vec3 LimitToLevel(const glm::vec3& point, float aspectRatio) const;

        ViewSettings m_settings;
        LevelSize m_levelSize;

        // The width that the player has chosen, and those after the last two ticks. See ViewSettings::visibleWidth.
        float m_chosenWidth;
        float m_previousWidth;
        float m_width;

        // The points on the ground in the middle of the picture after the last two ticks.
        glm::vec3 m_previousTarget{0.0f};
        glm::vec3 m_target{0.0f};

        glm::vec2 m_wantedLook{0.0f}; // See Look()
        glm::vec2 m_look{0.0f};

        // How far a blow has thrown the camera from there. It may look a little over the edge of the level.
        glm::vec3 m_push{0.0f};
        glm::vec3 m_previousThrow{0.0f};
        glm::vec3 m_throw{0.0f};
        glm::vec3 m_throwSpeed{0.0f}; // In meters per second

        // The same for a kick, as parts of the width that is seen.
        glm::vec3 m_previousKick{0.0f};
        glm::vec3 m_kick{0.0f};
        glm::vec3 m_kickSpeed{0.0f}; // In a second
    };
}
