#pragma once

#include "Renderer/DescriptorHeap.h"
#include "Renderer/Device.h"
#include "Renderer/GraphicsPipeline.h"
#include "Renderer/RenderTexture.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // Remembers where tracks have pressed the ground, until the level starts anew: a picture of the whole level from above.
    // Every print is drawn into it once, so old ones cost nothing, however many there are.
    //
    // It does not belong to the render graph, whose textures live as long as the passes that use them.
    class TrackMap
    {
    public:
        // The size of the level is in meters. The descriptor heap must stay where it is and live longer.
        [[nodiscard]] static std::expected<TrackMap, std::string> Create(const Device& device, DescriptorHeap& descriptorHeap,
                                                                         glm::vec2 levelSize);

        // Where shaders find it in the descriptor heap.
        [[nodiscard]] UINT GetDescriptorIndex() const;

        // Adds the prints of a buffer of TrackPrint. If the map has to be erased, that happens before. The descriptor heap
        // must be bound. Must be called in every frame that reads the map: a new one has no content yet.
        void Draw(ID3D12GraphicsCommandList* commandList, const GraphicsPipeline& pipeline, D3D12_GPU_VIRTUAL_ADDRESS prints,
                  std::size_t printCount, bool needToErase);

        // Of the pixels of the map.
        static constexpr DXGI_FORMAT Format = DXGI_FORMAT_R10G10B10A2_UNORM;

    private:
        TrackMap(RenderTexture texture, Platform::WindowSize size, glm::vec2 levelSize) noexcept;

        RenderTexture m_texture;
        Platform::WindowSize m_size;
        glm::vec2 m_levelSize;
        bool m_isNew = true;
    };
}
