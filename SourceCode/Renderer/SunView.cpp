#include "Renderer/SunView.h"

#include <glm/common.hpp>
#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // Nothing in a level is higher, in meters. A higher thing would lose a part of its shadow.
        constexpr float MaxHeight = 10.0f;

        // Shown around the picture, in meters: soft shadows look at what is beside a point, too.
        constexpr float Margin = 1.0f;
    }

    SunView CalculateSunView(const Camera& camera, float aspectRatio, const glm::vec3& directionToSun, int mapSize)
    {
        assert(directionToSun.y > 0.0f && mapSize > 0);

        // The sun looks from the origin, and its picture has the far side of the level at the top, like the one of the
        // camera. It never turns while the sun stands still.
        const glm::mat4 view = glm::lookAt(glm::vec3(0.0f), -directionToSun, glm::vec3(0.0f, 0.0f, -1.0f));

        // Everything that the camera shows lies between its corners on the ground and at the greatest height.
        glm::vec3 low(std::numeric_limits<float>::max());
        glm::vec3 high(std::numeric_limits<float>::lowest());
        for (const float height : {0.0f, MaxHeight})
            for (const float x : {-1.0f, 1.0f})
                for (const float y : {-1.0f, 1.0f})
                {
                    const glm::vec3 corner = FindPointAtHeight(camera, aspectRatio, glm::vec2(x, y), height);
                    const glm::vec3 point(view * glm::vec4(corner, 1.0f));
                    low = glm::min(low, point);
                    high = glm::max(high, point);
                }

        // Whole meters: tiny errors of the calculation must not change the size of the pixels from frame to frame.
        const float size = std::ceil(std::max(high.x - low.x, high.y - low.y) + Margin * 2.0f);
        const float texelSize = size / static_cast<float>(mapSize);
        const glm::vec2 middle = glm::floor(glm::vec2(low + high) * 0.5f / texelSize) * texelSize;

        // The sun looks along -Z. What throws a shadow into the picture can stand beside it, up to the greatest height.
        const float nearDistance = -high.z - MaxHeight / directionToSun.y - Margin;
        const float farDistance = -low.z + Margin;

        // The far distance is given in place of the near one and the other way round: this reverses the depth.
        const float halfSize = size * 0.5f;
        const glm::mat4 projection = glm::ortho(middle.x - halfSize, middle.x + halfSize, middle.y - halfSize,
                                                middle.y + halfSize, farDistance, nearDistance);

        return SunView{
            .viewProjection = projection * view,
            .width = size,
            .texelSize = texelSize,
            .depthRange = farDistance - nearDistance,
        };
    }
}
