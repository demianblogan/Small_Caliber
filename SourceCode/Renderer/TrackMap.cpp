#include "Renderer/TrackMap.h"

#include "Renderer/ShaderConstants.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace SmallCaliber::Renderer
{
    namespace
    {
        // About 3 cm for a pixel, so the links of a track can be told apart. A very large level gets larger pixels.
        constexpr float PixelsPerMeter = 32.0f;
        constexpr float MaxPixels = 8192.0f;

        // The untouched ground. A channel reaches from 0 to 1, but a height and a direction need numbers below zero, too:
        // this is their zero. The same number is in GroundShape.hlsli.
        constexpr float Zero = 512.0f / 1023.0f;

        RenderTextureDescription DescribeTexture(Platform::WindowSize size)
        {
            return RenderTextureDescription{
                .size = size,
                .format = TrackMap::Format,
                .clearColor = {Zero, Zero, Zero, 0.0f},
            };
        }
    }

    std::expected<TrackMap, std::string> TrackMap::Create(const Device& device, DescriptorHeap& descriptorHeap,
                                                          glm::vec2 levelSize)
    {
        const float scale = std::min(PixelsPerMeter, MaxPixels / std::max(levelSize.x, levelSize.y));
        const Platform::WindowSize size{
            .width = static_cast<int>(std::ceil(levelSize.x * scale)),
            .height = static_cast<int>(std::ceil(levelSize.y * scale)),
        };

        std::expected<RenderTexture, std::string> texture =
            RenderTexture::Create(device, descriptorHeap, DescribeTexture(size), "Map of the tracks");
        if (!texture.has_value())
            return std::unexpected(texture.error());

        return TrackMap(std::move(*texture), size, levelSize);
    }

    TrackMap::TrackMap(RenderTexture texture, Platform::WindowSize size, glm::vec2 levelSize) noexcept
        : m_texture(std::move(texture))
        , m_size(size)
        , m_levelSize(levelSize)
    {}

    UINT TrackMap::GetDescriptorIndex() const
    {
        return m_texture.GetDescriptorIndex();
    }

    void TrackMap::Draw(ID3D12GraphicsCommandList* commandList, const GraphicsPipeline& pipeline,
                        D3D12_GPU_VIRTUAL_ADDRESS prints, std::size_t printCount, bool needToErase)
    {
        if (printCount == 0 && !needToErase && !m_isNew)
            return;

        // The grass reads the map in its vertex shader and the ground in its pixel shader.
        constexpr D3D12_RESOURCE_STATES ReadState = D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE;
        constexpr D3D12_RESOURCE_STATES DrawState = D3D12_RESOURCE_STATE_RENDER_TARGET;
        if (!m_isNew)
        {
            const auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(m_texture.GetResource(), ReadState, DrawState);
            commandList->ResourceBarrier(1, &barrier);
        }

        if (needToErase || m_isNew)
            m_texture.Clear(commandList);
        m_isNew = false;

        if (printCount > 0)
        {
            const D3D12_CPU_DESCRIPTOR_HANDLE target = m_texture.GetTarget();
            const CD3DX12_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>(m_size.width), static_cast<float>(m_size.height));
            const CD3DX12_RECT scissor(0, 0, m_size.width, m_size.height);
            commandList->OMSetRenderTargets(1, &target, FALSE, nullptr);
            commandList->RSSetViewports(1, &viewport);
            commandList->RSSetScissorRects(1, &scissor);

            constexpr UINT VertexCount = 6;
            pipeline.Bind(commandList);
            GraphicsPipeline::SetConstants(commandList, TrackMapConstants{.levelSize = m_levelSize});
            GraphicsPipeline::SetInstances(commandList, prints);
            commandList->DrawInstanced(VertexCount, static_cast<UINT>(printCount), 0, 0);
        }

        const auto barrier = CD3DX12_RESOURCE_BARRIER::Transition(m_texture.GetResource(), DrawState, ReadState);
        commandList->ResourceBarrier(1, &barrier);
    }
}
