#pragma once

#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"

#include <array>
#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // Reads models from Assets/Models and brings them to the renderer. The names are those of the files without ".glb"; there
    // is one place in the result for each of them.
    [[nodiscard]] std::expected<void, std::string> LoadModels(Renderer::RenderSystem& renderSystem,
                                                              std::span<const std::string_view> names,
                                                              std::span<Renderer::ModelHandle> models);

    template <std::size_t Count>
    [[nodiscard]] std::expected<std::array<Renderer::ModelHandle, Count>, std::string> LoadModels(
        Renderer::RenderSystem& renderSystem, const std::array<std::string_view, Count>& names)
    {
        std::array<Renderer::ModelHandle, Count> models;
        if (const auto loaded = LoadModels(renderSystem, names, models); !loaded.has_value())
            return std::unexpected(loaded.error());

        return models;
    }
}
