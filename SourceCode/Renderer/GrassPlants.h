#pragma once

#include "Renderer/Device.h"

#include <cstdint>
#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // Lets a compute shader calculate every blade and every flower that is seen, once for all passes of a frame that draw
    // them. See GrassPlants.hlsl.
    class GrassPlants
    {
    public:
        [[nodiscard]] static std::expected<GrassPlants, std::string> Create(ID3D12Device* device);

        [[nodiscard]] bool HasRoomFor(std::uint32_t tileCount) const noexcept;

        // Makes room for more tiles. The video card must not be at work.
        [[nodiscard]] std::expected<void, std::string> Grow(const Device& device, std::uint32_t tileCount);

        // Writes the plants of the tiles. The addresses are those of the list of the tiles and of GroundConstants. The
        // descriptor heap must be bound. After it, everything else for compute shaders has to be bound anew.
        void Calculate(ID3D12GraphicsCommandList* commandList, D3D12_GPU_VIRTUAL_ADDRESS tiles, std::uint32_t tileCount,
                       D3D12_GPU_VIRTUAL_ADDRESS ground) const;

        // Of the plants, for the shaders that draw them.
        [[nodiscard]] D3D12_GPU_VIRTUAL_ADDRESS GetAddress() const noexcept;

    private:
        GrassPlants(Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature,
                    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState) noexcept;

        Microsoft::WRL::ComPtr<ID3D12RootSignature> m_rootSignature;
        Microsoft::WRL::ComPtr<ID3D12PipelineState> m_pipelineState;
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_buffer; // Empty until the first grass is seen
        std::uint32_t m_capacity = 0;                         // In tiles
    };
}
