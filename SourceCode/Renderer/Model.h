#pragma once

#include "Renderer/DrawList.h"
#include "Renderer/Mesh.h"
#include "Renderer/ModelData.h"
#include "Renderer/Texture.h"

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The meshes and textures of a model in the memory of the video card. Where its parts are is in the DrawList.
    class Model
    {
    public:
        // The model may be drawn after Finish() of the uploader. The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<Model, std::string> Create(ID3D12Device* device, ResourceUploader& uploader,
                                                                      DescriptorHeap& descriptorHeap, ModelData data,
                                                                      std::string_view name);

        // Draws the given copies of the batch. A pipeline for meshes with this detail, the descriptor heap and the buffer of
        // instances must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList, const DrawBatch& batch, const InstanceRange& instances,
                  MeshDetail detail) const;

    private:
        Model(std::vector<Mesh> meshes, Texture colorTexture, Texture surfaceTexture, Texture normalTexture) noexcept;

        std::vector<Mesh> m_meshes;
        Texture m_colorTexture;
        Texture m_surfaceTexture;
        Texture m_normalTexture;
    };
}
