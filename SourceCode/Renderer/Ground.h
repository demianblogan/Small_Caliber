#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/GroundData.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/ShaderConstants.h"
#include "Renderer/Texture.h"

#include <glm/mat4x4.hpp>

#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // The textures of the ground in the memory of the video card. Its shape is in GroundShape.hlsli.
    class Ground
    {
    public:
        // The ground may be drawn after Finish() of the uploader. The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<Ground, std::string> Create(ID3D12Device* device, ResourceUploader& uploader,
                                                                       DescriptorHeap& descriptorHeap, const GroundData& data);

        // What the shaders need in a frame. The matrix takes a point of the world to its place in the previous picture.
        [[nodiscard]] GroundConstants GetConstants(const glm::mat4& previousViewProjection) const noexcept;

        // The pipeline and the constants must be bound.
        static void Draw(ID3D12GraphicsCommandList* commandList);

    private:
        Ground(Texture color, Texture normals, Texture spots) noexcept;

        Texture m_color;
        Texture m_normals;
        Texture m_spots;
    };
}
