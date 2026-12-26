#pragma once

#include "Renderer/Camera.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstdint>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Stands for a model that the renderer keeps on the video card, see RenderSystem::AddModel().
    struct ModelHandle
    {
        std::uint32_t index = 0;
    };

    // One model at one place. Many objects can show the same model.
    struct SceneObject
    {
        ModelHandle model;

        // Takes a point of the model to its place in the world.
        glm::mat4 transform{1.0f};

        // In linear numbers. Only the painted parts of the model take it.
        glm::vec3 paintColor{1.0f};
    };

    // Everything that one frame shows. The game fills it, the renderer draws it and knows nothing about tanks or levels.
    struct Scene
    {
        Camera camera;
        std::vector<SceneObject> objects;
    };
}
