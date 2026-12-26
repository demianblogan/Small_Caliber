#include "Renderer/Camera.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>

#include <cassert>
#include <cmath>

namespace SmallCaliber::Renderer
{
    namespace
    {
        constexpr glm::vec3 WorldUp(0.0f, 1.0f, 0.0f);
    }

    CameraAxes CalculateAxes(const Camera& camera)
    {
        const glm::vec3 forward = glm::normalize(camera.target - camera.position);
        const glm::vec3 right = glm::normalize(glm::cross(forward, WorldUp));

        return CameraAxes{.right = right, .up = glm::cross(right, forward), .forward = forward};
    }

    glm::mat4 CalculateViewProjection(const Camera& camera, float aspectRatio)
    {
        assert(aspectRatio > 0.0f);
        assert(camera.nearDistance > 0.0f && camera.nearDistance < camera.farDistance);

        const glm::mat4 view = glm::lookAt(camera.position, camera.target, WorldUp);

        // The far distance is given in place of the near one and the other way round: this reverses the depth.
        const glm::mat4 projection =
            glm::perspective(camera.verticalFieldOfView, aspectRatio, camera.farDistance, camera.nearDistance);

        return projection * view;
    }

    glm::vec2 CalculateReach(const Camera& camera, float aspectRatio)
    {
        const float reachUp = std::tan(camera.verticalFieldOfView * 0.5f);

        return glm::vec2(reachUp * aspectRatio, reachUp);
    }

    glm::vec2 CalculateDepthFactors(const Camera& camera)
    {
        const float range = camera.farDistance - camera.nearDistance;

        return glm::vec2(camera.nearDistance * camera.farDistance / range, camera.nearDistance / range);
    }

    glm::vec3 FindPointAtHeight(const Camera& camera, float aspectRatio, const glm::vec2& place, float height)
    {
        const CameraAxes axes = CalculateAxes(camera);
        const glm::vec2 reach = CalculateReach(camera, aspectRatio) * place;
        const glm::vec3 direction = axes.forward + axes.right * reach.x + axes.up * reach.y;
        assert(direction.y < 0.0f && camera.position.y > height);

        return camera.position + direction * ((height - camera.position.y) / direction.y);
    }
}
