#pragma once

#include "Renderer/AntiAliasing.h"
#include "Renderer/Camera.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/FSRPreset.h"
#include "Renderer/LightingSettings.h"
#include "Renderer/Mark.h"
#include "Renderer/PostEffectSettings.h"
#include "Renderer/SceneLight.h"
#include "Renderer/Tape.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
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

        // Different for every object and the same in every frame, so that the renderer knows how far the object has moved.
        // Without it, the object counts as standing still.
        std::optional<std::uint32_t> id;

        // Takes a point of the model to its place in the world.
        glm::mat4 transform{1.0f};

        // In linear numbers. Only the painted parts of the model take it.
        glm::vec3 paintColor{1.0f};

        // Not needed for the ground: there is nothing below it, and it would cover the whole shadow map.
        bool isThrowingShadow = true;

        // For a model whose parts move: where its matrices start in Scene::nodeTransforms, one for every node. Empty if the
        // nodes stay as they are in the model.
        std::optional<std::size_t> firstNodeTransform;
    };

    // Everything that one frame shows. The game fills it, the renderer draws it and knows nothing about tanks or levels.
    struct Scene
    {
        Camera camera;
        std::vector<SceneObject> objects;

        // Take a point of a node to its place in the parent, in the same way as ModelNode::transform.
        std::vector<glm::mat4> nodeTransforms;

        // Drawn after the objects, which can hide it.
        std::vector<TapePiece> tape;

        // Drawn in this order, a later one over the earlier ones.
        std::vector<Mark> marks;

        // Since the start of the level, in seconds. The wind moves the clouds with it.
        double time = 0.0;

        SceneLight light;
        LightingSettings lighting;
        AntiAliasing antiAliasing = AntiAliasing::TAA;
        FSRPreset FSRQuality = FSRPreset::Quality;
        DLSSPreset DLSSQuality = DLSSPreset::Quality;

        // Takes the place of the one that NVIDIA recommends for the preset. Only for comparing them.
        std::optional<DLSSModel> testedDLSSModel;

        PostEffectSettings postEffects;
    };
}
