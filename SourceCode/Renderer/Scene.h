#pragma once

#include "Renderer/AntiAliasing.h"
#include "Renderer/Beacon.h"
#include "Renderer/Camera.h"
#include "Renderer/DLSSPreset.h"
#include "Renderer/DebrisPiece.h"
#include "Renderer/FSRPreset.h"
#include "Renderer/Flame.h"
#include "Renderer/Glow.h"
#include "Renderer/HitMark.h"
#include "Renderer/Lamp.h"
#include "Renderer/LightingSettings.h"
#include "Renderer/Mark.h"
#include "Renderer/PostEffectSettings.h"
#include "Renderer/Puff.h"
#include "Renderer/SceneLight.h"
#include "Renderer/ShockWave.h"
#include "Renderer/SurfaceMark.h"
#include "Renderer/Tape.h"
#include "Renderer/TrackPrint.h"
#include "Renderer/WaterPush.h"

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

        // Below 1 the things behind the object are seen through it. Only for the nodes from this one on, the ones before stay
        // as they are. The shadow does not change.
        float opacity = 1.0f;
        std::size_t firstTransparentNode = 0;

        // How far the wind moves a point one meter above the ground, in meters. It grows with the square of the height, as for
        // a rod that is fixed in the ground. 0 for everything that is stiff.
        float windBend = 0.0f;

        // How far a strong gust moves the leaves, in meters: every part of a crown swings in its own rhythm. Only for the
        // nodes from this one on, the ones before are the trunk.
        float leafShift = 0.0f;
        std::size_t firstLeafNode = 0;

        // The same as the bend of the wind for a blast that is as strong as an explosion is about 3 m away.
        float blastBend = 0.0f;

        // How much of both is left, from 0 to 1: a plant that lies on the ground does not move any more.
        float windShare = 1.0f;

        // How much of the paint a fire has taken, from 0 to 1.
        float burn = 0.0f;

        // What shells have left on it: a part of Scene::hitMarks.
        std::size_t firstHitMark = 0;
        std::size_t hitMarkCount = 0;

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

        // The ones of an object stand next to each other, see SceneObject.
        std::vector<HitMark> hitMarks;

        // Drawn after the objects, which can hide them.
        std::vector<DebrisPiece> debris;

        // Lie on the water and on the ground, under all debris.
        std::vector<SurfaceMark> surfaceMarks;

        // Drawn in this order after the objects, which can hide them, and over the debris. The farthest ones must come first.
        std::vector<Puff> puffs;

        // Drawn after the puffs, in any order.
        std::vector<Flame> flames;
        std::vector<Glow> glows;
        std::vector<Beacon> beacons;

        // Light everything around them. Only the first MaxLampCount ones are shown, see ShaderConstants.h.
        std::vector<Lamp> lamps;

        // Bend the grass and the leaves. Only the first MaxBlastCount ones are shown, see ShaderConstants.h.
        std::vector<ShockWave> blasts;

        // Only what has pushed the water since the last frame, and how many ticks have passed: the renderer lets the waves run
        // on, see WaterSurface. They are erased before the new ones are added.
        std::vector<WaterPush> newWaterPushes;
        std::uint32_t newWaterTickCount = 0;
        bool isWaterErased = false;

        // Where the picture is between the last two ticks, from 0 to 1, see Core::FixedTimestep.
        float interpolationFactor = 1.0f;

        // Drawn after the puffs.
        std::vector<TapePiece> tape;

        // Drawn in this order, a later one over the earlier ones.
        std::vector<Mark> marks;

        // Only what has come since the last frame: the renderer remembers the older ones until they are erased, which happens
        // before the new ones are added.
        std::vector<TrackPrint> newTrackPrints;
        bool areTracksErased = false;

        // Otherwise the meadow is flat.
        bool isGrassVolumetric = true;

        // Since the start of the level, in seconds. The wind moves the clouds with it.
        double time = 0.0;

        SceneLight light;
        LightingSettings lighting;
        AntiAliasing antiAliasing = AntiAliasing::TAA;
        FSRPreset FSRQuality = FSRPreset::Quality;
        DLSSPreset DLSSQuality = DLSSPreset::Quality;
        DLSSModel DLSSNetwork = DLSSModel::Convolutional;
        PostEffectSettings postEffects;

        // How hard the player was hit a moment ago, from 0 to 1. The edges of the picture become dark, and its colors drift
        // apart.
        float shock = 0.0f;
    };
}
