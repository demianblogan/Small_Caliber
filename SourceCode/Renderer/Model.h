#pragma once

#include "Renderer/Mesh.h"
#include "Renderer/ModelData.h"
#include "Renderer/Texture.h"

#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // A model in the memory of the video card.
    class Model
    {
    public:
        // The model may be drawn after Finish() of the uploader. The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<Model, std::string> Create(ID3D12Device* device, ResourceUploader& uploader,
                                                                      DescriptorHeap& descriptorHeap, ModelData data,
                                                                      std::string_view name);

        // The matrix takes a point of the model to its place in the world. The color of the paint is in linear numbers.
        // The pipeline of the meshes and the descriptor heap must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList, const glm::mat4& world, const glm::vec3& paintColor) const;

    private:
        // A mesh and the matrix that takes its points to their place in the model.
        struct Part
        {
            std::size_t mesh = 0;
            glm::mat4 transform{1.0f};
        };

        Model(std::vector<Mesh> meshes, std::vector<Part> parts, Texture colorTexture, Texture surfaceTexture,
              Texture normalTexture) noexcept;

        std::vector<Mesh> m_meshes;
        std::vector<Part> m_parts;
        Texture m_colorTexture;
        Texture m_surfaceTexture;
        Texture m_normalTexture;
    };
}
