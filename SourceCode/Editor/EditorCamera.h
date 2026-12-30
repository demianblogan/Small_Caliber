#pragma once

#include "Renderer/Camera.h"
#include "World/LevelCamera.h"

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace SmallCaliber::Editor
{
    // Looks at the level from the same direction as in the game, but goes wherever the designer wants, near and far.
    //
    // The aspect ratio of the picture is width / height. A place of the picture is (0, 0) in its middle and (1, 1) in its
    // upper right corner.
    class EditorCamera
    {
    public:
        // Has to be called before the first use and after every change of the size.
        void SetLevelSize(World::LevelSize size) noexcept;

        // Jumps to the point and sees as much as the player does.
        void Reset(const glm::vec3& point) noexcept;

        // The direction is right and down on the screen, from -1 to 1. The farther the camera, the faster it goes.
        void Move(glm::vec2 direction, float seconds) noexcept;

        // Moves at once so that the point of the ground comes to this place of the picture: the mouse pulls the ground.
        void Drag(const glm::vec3& point, glm::vec2 place, float aspectRatio);

        // Comes nearer with a positive number of steps. What is seen at the place stays there.
        void Zoom(float steps, glm::vec2 place, float aspectRatio);

        // Goes to the point, as near as in the game.
        void ShowPoint(const glm::vec3& point) noexcept;

        // As far away as in the game, or so far that the whole level is seen.
        void ShowGameView() noexcept;
        void ShowWholeLevel(float aspectRatio);

        // Goes on softly to where the other functions have sent it. Called once per frame.
        void Update(float seconds) noexcept;

        [[nodiscard]] Renderer::Camera GetCamera(float aspectRatio) const;

        // What the player would see if the tank stood in the middle of the picture. The camera of the game stops at the
        // border.
        [[nodiscard]] Renderer::Camera GetPlayerCamera(float aspectRatio) const;

        // True if the picture shows more than the player sees.
        [[nodiscard]] bool IsFartherThanPlayer() const noexcept;

    private:
        struct View
        {
            glm::vec3 target{0.0f}; // On the ground, in the middle of the picture
            float distance = 0.0f;  // From there to the camera
        };

        // Where the whole level is seen.
        [[nodiscard]] View FindWholeLevel(float aspectRatio) const;

        [[nodiscard]] glm::vec3 LimitToLevel(const glm::vec3& target) const noexcept;

        World::ViewSettings m_settings;
        World::LevelSize m_levelSize;
        View m_view;
        View m_goal;
    };
}
