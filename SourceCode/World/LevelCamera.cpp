#include "World/LevelCamera.h"

#include <glm/common.hpp>
#include <glm/geometric.hpp>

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

        // Of the spring that brings the camera back after a kick, in radians per second. It does not swing.
        constexpr float KickFrequency = 15.0f;

        // Keeps a coordinate between two limits. If they have changed places, there is no room to move: then the middle.
        float LimitCoordinate(float value, float low, float high)
        {
            return low < high ? std::clamp(value, low, high) : (low + high) * 0.5f;
        }
    }

    float CalculateViewDistance(const ViewSettings& settings)
    {
        return settings.visibleWidth * 0.5f / (std::tan(VerticalFieldOfView * 0.5f) * WideAspectRatio);
    }

    Renderer::Camera CreateLevelView(const ViewSettings& settings, const glm::vec3& target, float distance, float aspectRatio)
    {
        constexpr float ShortestFarDistance = 400.0f; // In meters
        constexpr float FarShare = 2.0f; // Of the distance: the upper edge of the picture is farther than its middle

        const glm::vec3 directionToCamera(0.0f, std::sin(settings.tilt), std::cos(settings.tilt));

        return Renderer::Camera{
            .position = target + directionToCamera * distance,
            .target = target,
            .verticalFieldOfView = CalculateFieldOfView(aspectRatio),
            .nearDistance = 1.0f,
            .farDistance = std::max(ShortestFarDistance, distance * FarShare),
        };
    }

    Renderer::Camera CreateOverviewCamera(LevelSize levelSize, float aspectRatio)
    {
        constexpr float Margin = 6.0f;        // In meters, around the level
        constexpr float HighestThing = 10.0f; // The top of a tree at the edge has to be seen, too
        constexpr float SmallTilt = 0.001f;   // The camera must not be right above its target

        const float reach = std::tan(VerticalFieldOfView * 0.5f);
        const float distance = HighestThing + std::max((levelSize.depth * 0.5f + Margin) / reach,
                                                       (levelSize.width * 0.5f + Margin) / (reach * aspectRatio));

        return Renderer::Camera{
            .position = glm::vec3(0.0f, distance, distance * SmallTilt),
            .target = glm::vec3(0.0f),
            .verticalFieldOfView = VerticalFieldOfView,
            .nearDistance = 1.0f,
            .farDistance = distance + 50.0f,
        };
    }

    LevelCamera::LevelCamera(const ViewSettings& settings, LevelSize levelSize) noexcept
        : m_settings(settings)
        , m_levelSize(levelSize)
        , m_chosenWidth(settings.visibleWidth)
        , m_previousWidth(settings.visibleWidth)
        , m_width(settings.visibleWidth)
    {}

    void LevelCamera::Zoom(float notches) noexcept
    {
        constexpr float WidthOfNotch = 0.87f; // Five notches lead from the widest view to the nearest one

        m_chosenWidth =
            std::clamp(m_chosenWidth * std::pow(WidthOfNotch, notches), m_settings.nearestWidth, m_settings.visibleWidth);
    }

    void LevelCamera::ToggleZoom() noexcept
    {
        const bool isWidest = m_chosenWidth == m_settings.visibleWidth;
        m_chosenWidth = isWidest ? m_settings.nearestWidth : m_settings.visibleWidth;
    }

    void LevelCamera::Reset(const glm::vec3& point, float aspectRatio)
    {
        m_previousWidth = m_width = m_chosenWidth;
        m_wantedLook = m_look = glm::vec2(0.0f);
        m_target = LimitToLevel(point, aspectRatio);
        m_previousTarget = m_target;
        m_push = m_previousThrow = m_throw = m_throwSpeed = glm::vec3(0.0f);
        m_previousKick = m_kick = m_kickSpeed = glm::vec3(0.0f);
    }

    void LevelCamera::Look(const glm::vec2& side) noexcept
    {
        m_wantedLook = glm::clamp(side, -1.0f, 1.0f);
    }

    void LevelCamera::Update(const glm::vec3& point, float aspectRatio, float seconds)
    {
        assert(m_settings.followTime > 0.0f && m_settings.zoomTime > 0.0f && m_settings.lookTime > 0.0f);

        m_previousWidth = m_width;
        m_width = glm::mix(m_width, m_chosenWidth, 1.0f - std::exp(-seconds / m_settings.zoomTime));

        // A part of the picture and not of the world: who has come nearer would lose the tank otherwise. Up is -Z.
        m_look = glm::mix(m_look, m_wantedLook, 1.0f - std::exp(-seconds / m_settings.lookTime));
        const float reach = m_width / m_settings.visibleWidth;
        const glm::vec3 look(m_look.x * m_settings.lookSide * reach, 0.0f,
                             -m_look.y * (m_look.y > 0.0f ? m_settings.lookUp : m_settings.lookDown) * reach);

        // Limited twice: a camera that goes away faster than it follows would look over the edge of the level.
        m_previousTarget = m_target;
        const float step = 1.0f - std::exp(-seconds / m_settings.followTime);
        m_target = LimitToLevel(glm::mix(m_target, LimitToLevel(point + look, aspectRatio), step), aspectRatio);

        // The camera drifts after the push on a spring that does not swing, while the push itself fades away. So it neither
        // starts nor stops with a jerk, and is hardly faster than the car was before the blow.
        constexpr float FadeTime = 0.3f;  // In seconds
        constexpr float Frequency = 8.0f; // In radians per second
        m_push *= std::exp(-seconds / FadeTime);
        m_previousThrow = m_throw;
        m_throwSpeed += ((m_push - m_throw) * Frequency - m_throwSpeed * 2.0f) * (Frequency * seconds);
        m_throw += m_throwSpeed * seconds;

        m_previousKick = m_kick;
        // The exact movement of such a spring: this one is too fast for small steps.
        const float fading = std::exp(-KickFrequency * seconds);
        const glm::vec3 push = m_kickSpeed + m_kick * KickFrequency;
        m_kick = (m_kick + push * seconds) * fading;
        m_kickSpeed = (m_kickSpeed - push * (KickFrequency * seconds)) * fading;
    }

    void LevelCamera::Push(const glm::vec3& lostVelocity)
    {
        constexpr float Strength = 0.2f; // In meters for every lost meter per second. The camera gets about a third as far
        constexpr float MaxPush = 2.0f;  // In meters

        m_push += lostVelocity * Strength;
        if (const float length = glm::length(m_push); length > MaxPush)
            m_push *= MaxPush / length;
    }

    void LevelCamera::Kick(const glm::vec3& direction, float strength)
    {
        constexpr float Reach = 0.0055f;        // Of the width that is seen: about 10 pixels of a Full HD picture
        constexpr float EulerNumber = 2.71828f; // The spring lets a push get as far as its speed / (frequency * e)

        m_kickSpeed += direction * (strength * Reach * KickFrequency * EulerNumber);
    }

    Renderer::Camera LevelCamera::GetCamera(float aspectRatio, float interpolationFactor) const
    {
        const float width = glm::mix(m_previousWidth, m_width, interpolationFactor);

        return CreateView(glm::mix(m_previousKick, m_kick, interpolationFactor) * width, aspectRatio, interpolationFactor);
    }

    Renderer::Camera LevelCamera::GetSteadyCamera(float aspectRatio, float interpolationFactor) const
    {
        return CreateView(glm::vec3(0.0f), aspectRatio, interpolationFactor);
    }

    Renderer::Camera LevelCamera::GetWidestView(float aspectRatio) const
    {
        return CreateLevelView(m_settings, m_target, CalculateViewDistance(m_settings), aspectRatio);
    }

    Renderer::Camera LevelCamera::CreateView(const glm::vec3& shift, float aspectRatio, float interpolationFactor) const
    {
        const glm::vec3 target = glm::mix(m_previousTarget + m_previousThrow, m_target + m_throw, interpolationFactor) + shift;
        const ViewSettings settings = GetSettingsWithWidth(glm::mix(m_previousWidth, m_width, interpolationFactor));

        return CreateLevelView(settings, target, CalculateViewDistance(settings), aspectRatio);
    }

    ViewSettings LevelCamera::GetSettingsWithWidth(float width) const noexcept
    {
        ViewSettings settings = m_settings;
        settings.visibleWidth = width;

        return settings;
    }

    glm::vec3 LevelCamera::LimitToLevel(const glm::vec3& point, float aspectRatio) const
    {
        const float distance = CalculateViewDistance(GetSettingsWithWidth(m_width));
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
