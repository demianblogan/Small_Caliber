#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/GroundData.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/ShaderConstants.h"
#include "Renderer/Texture.h"
#include "Renderer/Wind.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <expected>
#include <string>
#include <string_view>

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
        [[nodiscard]] GroundConstants GetConstants(const glm::mat4& previousViewProjection, const WindState& wind,
                                                   const WindState& previousWind, UINT trackTexture, bool isGrassVolumetric,
                                                   UINT waterNoiseTexture) const noexcept;

        // The pipeline and the constants must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList) const;

    private:
        struct Material
        {
            Texture color;
            Texture normals;
        };

        // The buffer of the pieces of GroundPieces: first the flat ones.
        struct Pieces
        {
            Microsoft::WRL::ComPtr<D3D12MA::Allocation> buffer;
            UINT flatCount = 0;
            UINT bedCount = 0;
        };

        Ground(Material meadow, Material dirt, Material sand, Texture spots, Texture map, glm::vec2 mapSize,
               Pieces pieces) noexcept;

        [[nodiscard]] static std::expected<Material, std::string> CreateMaterial(ID3D12Device* device,
                                                                                 ResourceUploader& uploader,
                                                                                 DescriptorHeap& descriptorHeap,
                                                                                 const GroundMaterialData& data,
                                                                                 std::string_view name);

        Material m_meadow;
        Material m_dirt;
        Material m_sand;
        Texture m_spots;
        Texture m_map;
        glm::vec2 m_mapSize;
        Pieces m_pieces;
    };
}
