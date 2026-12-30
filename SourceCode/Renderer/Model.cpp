#include "Renderer/Model.h"

#include "Renderer/GraphicsPipeline.h"

#include <format>
#include <utility>

namespace SmallCaliber::Renderer
{
    std::expected<Model, std::string> Model::Create(ID3D12Device* device, ResourceUploader& uploader,
                                                    DescriptorHeap& descriptorHeap, ModelData data, std::string_view name)
    {
        std::vector<Mesh> meshes;
        for (std::size_t index = 0; index < data.meshes.size(); ++index)
        {
            std::expected<Mesh, std::string> mesh =
                Mesh::Create(uploader, data.meshes[index], std::format("mesh {} of {}", index, name));
            if (!mesh.has_value())
                return std::unexpected(mesh.error());

            meshes.push_back(std::move(*mesh));
        }

        std::expected<Texture, std::string> color = Texture::Create(device, uploader, descriptorHeap, data.colorTexture,
                                                                    ColorSpace::sRGB, std::format("Color of {}", name));
        if (!color.has_value())
            return std::unexpected(color.error());

        std::expected<Texture, std::string> surface = Texture::Create(device, uploader, descriptorHeap, data.surfaceTexture,
                                                                      ColorSpace::Linear, std::format("Surface of {}", name));
        if (!surface.has_value())
            return std::unexpected(surface.error());

        std::expected<Texture, std::string> normal = Texture::Create(device, uploader, descriptorHeap, data.normalTexture,
                                                                     ColorSpace::Linear, std::format("Normals of {}", name));
        if (!normal.has_value())
            return std::unexpected(normal.error());

        return Model(std::move(meshes), std::move(*color), std::move(*surface), std::move(*normal));
    }

    Model::Model(std::vector<Mesh> meshes, Texture colorTexture, Texture surfaceTexture, Texture normalTexture) noexcept
        : m_meshes(std::move(meshes))
        , m_colorTexture(std::move(colorTexture))
        , m_surfaceTexture(std::move(surfaceTexture))
        , m_normalTexture(std::move(normalTexture))
    {}

    void Model::Draw(ID3D12GraphicsCommandList* commandList, const DrawBatch& batch, const InstanceRange& instances,
                     MeshDetail detail) const
    {
        const BatchConstants constants{
            .colorTexture = m_colorTexture.GetDescriptorIndex(),
            .surfaceTexture = m_surfaceTexture.GetDescriptorIndex(),
            .normalTexture = m_normalTexture.GetDescriptorIndex(),
            .firstInstance = instances.first,
        };
        GraphicsPipeline::SetConstants(commandList, constants);
        m_meshes[batch.mesh].Draw(commandList, detail, instances.count);
    }
}
