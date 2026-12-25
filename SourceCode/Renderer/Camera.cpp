#include "Renderer/Camera.h"

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>

#include <cassert>

namespace SmallCaliber::Renderer
{
    glm::mat4 CalculateViewProjection(const Camera& camera, float aspectRatio)
    {
        assert(aspectRatio > 0.0f);
        assert(camera.nearDistance > 0.0f && camera.nearDistance < camera.farDistance);

        constexpr glm::vec3 WorldUp(0.0f, 1.0f, 0.0f);
        const glm::mat4 view = glm::lookAt(camera.position, camera.target, WorldUp);

        // The far distance is given in place of the near one and the other way round: this reverses the depth.
        const glm::mat4 projection =
            glm::perspective(camera.verticalFieldOfView, aspectRatio, camera.farDistance, camera.nearDistance);

        return projection * view;
    }
}
