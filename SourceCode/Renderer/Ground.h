#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/GroundData.h"
#include "Renderer/GroundPieces.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/ShaderConstants.h"
#include "Renderer/Texture.h"
#include "Renderer/Wind.h"

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // The textures of the ground in the memory of the video card. Its shape is in GroundShape.hlsli.
    class Ground
    {
    public:
        // The ground may be drawn after Finish() of the uploader. The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<Ground, std::string> Create(ID3D12Device* device, ResourceUploader& uploader,
                                                                       DescriptorHeap& descriptorHeap, const GroundData& data);

        // The part of the ground that differs from level to level.
        struct Shape
        {
            Texture map;
            glm::vec2 mapSize;

            // The pieces of GroundPieces: first the flat ones.
            Microsoft::WRL::ComPtr<D3D12MA::Allocation> pieces;
            UINT flatCount = 0;
            std::vector<GroundPiece> bed; // Also here, to find those that are seen
        };

        // The shape may be used after Finish() of the uploader.
        [[nodiscard]] static std::expected<Shape, std::string> CreateShape(ID3D12Device* device, ResourceUploader& uploader,
                                                                           DescriptorHeap& descriptorHeap,
                                                                           const GroundLayout& layout);

        // The video card must not use the last one any more.
        void SetShape(Shape shape) noexcept;

        // Replaces a part of the map, see RenderSystem::UpdateGroundMap(). The video card must not use it at this moment.
        [[nodiscard]] std::expected<void, std::string> UpdateMap(ResourceUploader& uploader, const TextureData& part,
                                                                 glm::ivec2 firstPixel);
        [[nodiscard]] glm::vec2 GetMapSize() const noexcept;

        // What the shaders need in a frame. The matrix takes a point of the world to its place in the previous picture.
        [[nodiscard]] GroundConstants GetConstants(const glm::mat4& previousViewProjection, const WindState& wind,
                                                   const WindState& previousWind, UINT trackTexture, bool isGrassVolumetric,
                                                   UINT waterNoiseTexture) const noexcept;

        // Finds the pieces that the next drawings need. The matrix takes a point of the world to its place in the picture.
        void SelectPieces(const glm::mat4& viewProjection);

        // The pipeline and the constants must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList) const;

    private:
        struct Material
        {
            Texture color;
            Texture normals;
        };

        Ground(Material meadow, Material dirt, Material sand, Texture spots, Shape shape) noexcept;

        [[nodiscard]] static std::expected<Material, std::string> CreateMaterial(ID3D12Device* device,
                                                                                 ResourceUploader& uploader,
                                                                                 DescriptorHeap& descriptorHeap,
                                                                                 const GroundMaterialData& data,
                                                                                 std::string_view name);

        Material m_meadow;
        Material m_dirt;
        Material m_sand;
        Texture m_spots;
        Shape m_shape;
        std::vector<GroundPieceRange> m_seenBed;
    };
}
