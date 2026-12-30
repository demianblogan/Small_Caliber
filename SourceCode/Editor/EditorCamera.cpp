#include "Editor/EditorCamera.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cmath>

namespace SmallCaliber::Editor
{
    void EditorCamera::SetLevelSize(World::LevelSize size) noexcept
    {
        m_levelSize = size;
        m_goal.target = LimitToLevel(m_goal.target);
    }

    void EditorCamera::Reset(const glm::vec3& point) noexcept
    {
        m_goal = View{.target = LimitToLevel(point), .distance = World::CalculateViewDistance(m_settings)};
        m_view = m_goal;
    }

    void EditorCamera::Move(glm::vec2 direction, float seconds) noexcept
    {
        constexpr float Speed = 0.8f; // In meters per second for every meter between the camera and the ground

        const glm::vec2 way = direction * (Speed * m_goal.distance * seconds);
        m_goal.target = LimitToLevel(m_goal.target + glm::vec3(way.x, 0.0f, way.y));
    }

    void EditorCamera::Drag(const glm::vec3& point, glm::vec2 place, float aspectRatio)
    {
        const glm::vec3 seen = Renderer::FindPointAtHeight(GetCamera(aspectRatio), aspectRatio, place, point.y);
        m_view.target = LimitToLevel(m_view.target + point - seen);
        m_goal = m_view;
    }

    void EditorCamera::Zoom(float steps, glm::vec2 place, float aspectRatio)
    {
        constexpr float StepShare = 0.85f; // Of the distance is left after one step
        constexpr float MinDistance = 8.0f;
        constexpr float FarthestShare = 1.3f; // Of the distance at which the whole level is seen

        const float gameDistance = World::CalculateViewDistance(m_settings);
        const float farthest = std::max(FindWholeLevel(aspectRatio).distance, gameDistance) * FarthestShare;
        const float distance = std::clamp(m_goal.distance * std::pow(StepShare, steps), MinDistance, farthest);

        // The way on the ground from the middle of the picture to the place grows with the distance.
        const glm::vec3 wayAtOneMeter = Renderer::FindPointAtHeight(
            World::CreateLevelView(m_settings, glm::vec3(0.0f), 1.0f, aspectRatio), aspectRatio, place, 0.0f);
        m_goal.target = LimitToLevel(m_goal.target + wayAtOneMeter * (m_goal.distance - distance));
        m_goal.distance = distance;
    }

    void EditorCamera::ShowPoint(const glm::vec3& point) noexcept
    {
        m_goal.target = LimitToLevel(point);
        ShowGameView();
    }

    void EditorCamera::ShowGameView() noexcept
    {
        m_goal.distance = World::CalculateViewDistance(m_settings);
    }

    void EditorCamera::ShowWholeLevel(float aspectRatio)
    {
        m_goal = FindWholeLevel(aspectRatio);
    }

    void EditorCamera::Update(float seconds) noexcept
    {
        constexpr float FollowTime = 0.07f; // Two thirds of the way in this time, in seconds

        // Both parts go the same share of their way. Therefore the place that Zoom() keeps also stays during the movement.
        const float share = 1.0f - std::exp(-seconds / FollowTime);
        m_view.target = glm::mix(m_view.target, m_goal.target, share);
        m_view.distance = glm::mix(m_view.distance, m_goal.distance, share);
    }

    Renderer::Camera EditorCamera::GetCamera(float aspectRatio) const
    {
        return World::CreateLevelView(m_settings, m_view.target, m_view.distance, aspectRatio);
    }

    Renderer::Camera EditorCamera::GetPlayerCamera(float aspectRatio) const
    {
        World::LevelCamera camera(m_settings, m_levelSize);
        camera.Reset(m_view.target, aspectRatio);

        return camera.GetCamera(aspectRatio, 1.0f);
    }

    bool EditorCamera::IsFartherThanPlayer() const noexcept
    {
        constexpr float ClearDifference = 1.05f;

        return m_view.distance > World::CalculateViewDistance(m_settings) * ClearDifference;
    }

    EditorCamera::View EditorCamera::FindWholeLevel(float aspectRatio) const
    {
        constexpr float Margin = 5.0f;     // In meters, around the level
        constexpr float UpperEdge = 0.88f; // The bar of the editor hides what is above it

        // How far the picture reaches at a distance of one meter. The lower edge shows the least from side to side.
        const Renderer::Camera camera = World::CreateLevelView(m_settings, glm::vec3(0.0f), 1.0f, aspectRatio);
        const glm::vec3 lowerCorner = Renderer::FindPointAtHeight(camera, aspectRatio, glm::vec2(1.0f, -1.0f), 0.0f);
        const float reachUp = -Renderer::FindPointAtHeight(camera, aspectRatio, glm::vec2(0.0f, UpperEdge), 0.0f).z;
        const float reachDown = lowerCorner.z;

        const float distance = std::max((m_levelSize.depth + 2.0f * Margin) / (reachUp + reachDown),
                                        (m_levelSize.width * 0.5f + Margin) / lowerCorner.x);

        // The level is in the middle of what is seen, and up on the screen is -Z.
        return View{.target = glm::vec3(0.0f, 0.0f, (reachUp - reachDown) * 0.5f * distance), .distance = distance};
    }

    glm::vec3 EditorCamera::LimitToLevel(const glm::vec3& target) const noexcept
    {
        constexpr float Margin = 20.0f; // In meters. The landscape behind the border is made in the editor, too

        const glm::vec3 reach(m_levelSize.width * 0.5f + Margin, 0.0f, m_levelSize.depth * 0.5f + Margin);

        return glm::clamp(target, -reach, reach);
    }
}
