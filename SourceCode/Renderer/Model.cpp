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

        // A parent stands before its children, so its own matrix is ready when they need it.
        std::vector<glm::mat4> transforms;
        std::vector<Part> parts;
        for (const ModelNode& node : data.nodes)
        {
            transforms.push_back(node.parent.has_value() ? transforms[*node.parent] * node.transform : node.transform);
            if (node.mesh.has_value())
                parts.push_back(Part{.mesh = *node.mesh, .transform = transforms.back()});
        }

        std::expected<Texture, std::string> color = Texture::Create(
            device, uploader, descriptorHeap, std::move(data.colorImage), ColorSpace::sRGB, std::format("Color of {}", name));
        if (!color.has_value())
            return std::unexpected(color.error());

        std::expected<Texture, std::string> surface =
            Texture::Create(device, uploader, descriptorHeap, std::move(data.surfaceImage), ColorSpace::Linear,
                            std::format("Surface of {}", name));
        if (!surface.has_value())
            return std::unexpected(surface.error());

        std::expected<Texture, std::string> normal =
            Texture::Create(device, uploader, descriptorHeap, std::move(data.normalImage), ColorSpace::Linear,
                            std::format("Normals of {}", name));
        if (!normal.has_value())
            return std::unexpected(normal.error());

        return Model(std::move(meshes), std::move(parts), std::move(*color), std::move(*surface), std::move(*normal));
    }

    Model::Model(std::vector<Mesh> meshes, std::vector<Part> parts, Texture colorTexture, Texture surfaceTexture,
                 Texture normalTexture) noexcept
        : m_meshes(std::move(meshes))
        , m_parts(std::move(parts))
        , m_colorTexture(std::move(colorTexture))
        , m_surfaceTexture(std::move(surfaceTexture))
        , m_normalTexture(std::move(normalTexture))
    {}

    void Model::Draw(ID3D12GraphicsCommandList* commandList, const glm::mat4& world, const glm::vec3& paintColor) const
    {
        for (const Part& part : m_parts)
        {
            const ObjectConstants constants{
                .world = world * part.transform,
                .paintColor = paintColor,
                .colorTexture = m_colorTexture.GetDescriptorIndex(),
                .surfaceTexture = m_surfaceTexture.GetDescriptorIndex(),
                .normalTexture = m_normalTexture.GetDescriptorIndex(),
            };
            GraphicsPipeline::SetConstants(commandList, constants);
            m_meshes[part.mesh].Draw(commandList);
        }
    }
}
