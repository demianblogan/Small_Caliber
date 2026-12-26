#include "World/LevelCamera.h"

#include <glm/common.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>

namespace SmallCaliber::World
{
    namespace
    {
        constexpr float WideAspectRatio = 16.0f / 9.0f;

        // The angle between the upper and the lower edge of a 16:9 picture. A small angle looks calm: things at the edge
        // are seen from nearly the same side as things in the middle.
        constexpr float VerticalFieldOfView = glm::radians(35.0f);

        // In a very narrow window the picture would otherwise reach up to the horizon.
        constexpr float MaxVerticalFieldOfView = glm::radians(100.0f);

        float CalculateFieldOfView(float aspectRatio)
        {
            assert(aspectRatio > 0.0f);

            if (aspectRatio >= WideAspectRatio)
                return VerticalFieldOfView;

            // The angle from side to side stays, so the vertical one grows.
            const float halfTangent = std::tan(VerticalFieldOfView * 0.5f) * WideAspectRatio / aspectRatio;

            return std::min(2.0f * std::atan(halfTangent), MaxVerticalFieldOfView);
        }

        // From the camera to the point it looks at.
        float CalculateDistance(const ViewSettings& settings)
        {
            return settings.visibleWidth * 0.5f / (std::tan(VerticalFieldOfView * 0.5f) * WideAspectRatio);
        }

        // Keeps a coordinate between two limits. If they have changed places, there is no room to move: then the middle.
        float LimitCoordinate(float value, float low, float high)
        {
            return low < high ? std::clamp(value, low, high) : (low + high) * 0.5f;
        }
    }

    LevelCamera::LevelCamera(const ViewSettings& settings, LevelSize levelSize) noexcept
        : m_settings(settings)
        , m_levelSize(levelSize)
    {}

    void LevelCamera::Reset(const glm::vec3& point, float aspectRatio)
    {
        m_target = LimitToLevel(point, aspectRatio);
        m_previousTarget = m_target;
    }

    void LevelCamera::Update(const glm::vec3& point, float aspectRatio, float seconds)
    {
        assert(m_settings.followTime > 0.0f);

        m_previousTarget = m_target;
        const float step = 1.0f - std::exp(-seconds / m_settings.followTime);
        m_target = glm::mix(m_target, LimitToLevel(point, aspectRatio), step);
    }

    Renderer::Camera LevelCamera::GetCamera(float aspectRatio, float interpolationFactor) const
    {
        const glm::vec3 target = glm::mix(m_previousTarget, m_target, interpolationFactor);
        const glm::vec3 directionToCamera(0.0f, std::sin(m_settings.tilt), std::cos(m_settings.tilt));

        return Renderer::Camera{
            .position = target + directionToCamera * CalculateDistance(m_settings),
            .target = target,
            .verticalFieldOfView = CalculateFieldOfView(aspectRatio),
            .nearDistance = 1.0f,
            .farDistance = 400.0f,
        };
    }

    glm::vec3 LevelCamera::LimitToLevel(const glm::vec3& point, float aspectRatio) const
    {
        const float distance = CalculateDistance(m_settings);
        const float height = distance * std::sin(m_settings.tilt);
        const float distanceOnGround = distance * std::cos(m_settings.tilt);
        const float halfFieldOfView = CalculateFieldOfView(aspectRatio) * 0.5f;

        // How far the picture reaches on the ground from the point in its middle. Because of the tilt it reaches farther
        // up than down. The angles are never 0: the view stays below the horizon.
        const float reachUp = height / std::tan(m_settings.tilt - halfFieldOfView) - distanceOnGround;
        const float reachDown = distanceOnGround - height / std::tan(m_settings.tilt + halfFieldOfView);
        const float reachSide = distance * std::tan(halfFieldOfView) * aspectRatio;

        const float halfWidth = m_levelSize.width * 0.5f + m_settings.visibleBorder;
        const float halfDepth = m_levelSize.depth * 0.5f + m_settings.visibleBorder;

        // Up on the screen is -Z.
        return glm::vec3(LimitCoordinate(point.x, -halfWidth + reachSide, halfWidth - reachSide), 0.0f,
                         LimitCoordinate(point.z, -halfDepth + reachUp, halfDepth - reachDown));
    }
}
