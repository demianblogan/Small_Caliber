#pragma once

#include "Physics/PhysicsWorld.h"
#include "Renderer/RenderSystem.h"
#include "World/LevelCamera.h"

#include <entt/entity/registry.hpp>

#include <expected>
#include <string>

namespace SmallCaliber::Gameplay
{
    // About 2.5 x 2 screens.
    constexpr World::LevelSize TestGroundSize{.width = 116.0f, .depth = 60.0f};

    // Fills the registry and the physics with a level for trying things out: ground with squares, on which speed can be seen,
    // and blocks as obstacles. Later, levels come from files.
    [[nodiscard]] std::expected<void, std::string> CreateTestGround(entt::registry& registry, Physics::PhysicsWorld& physics,
                                                                    Renderer::RenderSystem& renderSystem);
}
