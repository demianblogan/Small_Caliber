#include "Gameplay/ModelLoading.h"

#include "Platform/ExecutableDirectory.h"

#include <cassert>
#include <format>
#include <utility>

namespace SmallCaliber::Gameplay
{
    std::expected<void, std::string> LoadModels(Renderer::RenderSystem& renderSystem, std::span<const std::string_view> names,
                                                std::span<Renderer::ModelHandle> models, const ModelVisitor& visit)
    {
        assert(names.size() == models.size());

        for (std::size_t index = 0; index < names.size(); ++index)
        {
            std::expected<Renderer::ModelData, std::string> data = Renderer::LoadModel(
                Platform::GetExecutableDirectory() / "Assets" / "Models" / std::format("{}.glb", names[index]));
            if (!data.has_value())
                return std::unexpected(data.error());

            if (visit)
                visit(index, *data);

            const std::expected<Renderer::ModelHandle, std::string> model =
                renderSystem.AddModel(std::move(*data), names[index]);
            if (!model.has_value())
                return std::unexpected(model.error());

            models[index] = *model;
        }

        return {};
    }
}
