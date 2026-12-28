#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/ResourceUploader.h"
#include "Renderer/Texture.h"
#include "Renderer/WaterData.h"

#include <expected>
#include <span>
#include <string>

namespace SmallCaliber::Renderer
{
    // The surface of all brooks in the memory of the video card. Water.hlsl says how it looks.
    class Water
    {
    public:
        // There must be at least one stream. The water may be drawn after Finish() of the uploader. The descriptor heap must
        // stay where it is and live longer.
        [[nodiscard]] static std::expected<Water, std::string> Create(ID3D12Device* device, ResourceUploader& uploader,
                                                                      DescriptorHeap& descriptorHeap,
                                                                      std::span<const WaterStream> streams);

        // A place in the descriptor heap, for GroundConstants.
        [[nodiscard]] UINT GetNoiseTexture() const noexcept;

        // The pipeline and the constants must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList) const;

    private:
        Water(Microsoft::WRL::ComPtr<D3D12MA::Allocation> rows, UINT segmentCount, Texture noise) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_rows;
        UINT m_segmentCount;
        Texture m_noise;
    };
}
