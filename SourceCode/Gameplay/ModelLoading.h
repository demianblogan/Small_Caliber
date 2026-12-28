#pragma once

#include "Renderer/ModelData.h"
#include "Renderer/RenderSystem.h"
#include "Renderer/Scene.h"

#include <array>
#include <cstddef>
#include <expected>
#include <functional>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Gameplay
{
    // Gets the number of the name in the list.
    using ModelVisitor = std::function<void(std::size_t index, const Renderer::ModelData& model)>;

    // Reads models from Assets/Models and brings them to the renderer. The names are those of the files without ".glb"; there
    // is one place in the result for each of them. The function sees every model before it goes to the video card.
    [[nodiscard]] std::expected<void, std::string> LoadModels(Renderer::RenderSystem& renderSystem,
                                                              std::span<const std::string_view> names,
                                                              std::span<Renderer::ModelHandle> models,
                                                              const ModelVisitor& visit = {});

    template <std::size_t Count>
    [[nodiscard]] std::expected<std::array<Renderer::ModelHandle, Count>, std::string> LoadModels(
        Renderer::RenderSystem& renderSystem, const std::array<std::string_view, Count>& names, const ModelVisitor& visit = {})
    {
        std::array<Renderer::ModelHandle, Count> models;
        if (const auto loaded = LoadModels(renderSystem, names, models, visit); !loaded.has_value())
            return std::unexpected(loaded.error());

        return models;
    }
}
