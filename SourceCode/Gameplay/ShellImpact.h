#pragma once

#include "Core/Math/RandomGenerator.h"
#include "Gameplay/FlyingDebris.h"
#include "Gameplay/FlyingGlows.h"
#include "Gameplay/FlyingShells.h"
#include "Gameplay/PuffCloud.h"
#include "Gameplay/ShockWaves.h"
#include "Gameplay/Solid.h"
#include "Gameplay/SurfaceMarks.h"
#include "Gameplay/WaterMotion.h"
#include "Renderer/TrackPrint.h"
#include "World/GroundMap.h"

#include <entt/entity/registry.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

#include <vector>

namespace SmallCaliber::Gameplay
{
    // Everything that an explosion is added to.
    struct ImpactEffects
    {
        Core::RandomGenerator& random;
        FlyingGlows& glows;
        PuffCloud& puffs;
        FlyingDebris& debris;
        SurfaceMarks& marks;
        ShockWaves& waves;
        WaterMotion& waterMotion;
        std::vector<Renderer::TrackPrint>& prints;
    };

    // What a shell meets there if nothing stands in its way. A bridge is made of wood.
    [[nodiscard]] Material FindGroundMaterial(const World::GroundMap& ground, glm::vec2 place);

    // A shell explodes: fire for a moment, light, a fountain of whatever it has hit, gray smoke and a wave through the air. On
    // the ground a burnt spot stays. In water there is hardly any fire: it splashes up, falls back and makes waves. A tank
    // that is hit sways on its springs. Nothing is damaged here.
    void AddShellImpact(entt::registry& registry, const ShellHit& hit, const World::GroundMap& ground, ImpactEffects& effects);

    // A tank is destroyed: a larger explosion than the one of a shell, with flakes of its paint and black smoke.
    void AddTankExplosion(const glm::vec3& place, const glm::vec3& paintColor, const World::GroundMap& ground,
                          ImpactEffects& effects);
}
