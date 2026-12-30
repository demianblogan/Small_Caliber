#pragma once

#include "Renderer/CommandQueue.h"
#include "Renderer/Device.h"
#include "Renderer/TextureData.h"

#include <glm/vec2.hpp>

#include <cstddef>
#include <expected>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace SmallCaliber::Renderer
{
    // Brings data into the memory of the video card. The processor cannot write there directly, so the data goes through a
    // staging buffer, which both can reach, and the card copies it from there. Many resources are collected and copied
    // together, for example a whole level.
    class ResourceUploader
    {
    public:
        // The device must live longer than the uploader.
        [[nodiscard]] static std::expected<ResourceUploader, std::string> Create(const Device& device);

        // The buffer may be used after Finish(). The name (ASCII) is shown in messages of the debug layer and in RenderDoc.
        [[nodiscard]] std::expected<Microsoft::WRL::ComPtr<D3D12MA::Allocation>, std::string> CreateBuffer(
            std::span<const std::byte> data, std::string_view name);

        // The same for a texture, which vertex and pixel shaders may read. The format must fit the one of the data.
        [[nodiscard]] std::expected<Microsoft::WRL::ComPtr<D3D12MA::Allocation>, std::string> CreateTexture(
            const TextureData& data, DXGI_FORMAT format, std::string_view name);

        // Replaces a rectangle of an RGBA texture that CreateTexture() has made, see Texture::Update(). The card must not use
        // it.
        [[nodiscard]] std::expected<void, std::string> UpdateTexture(ID3D12Resource* texture, const TextureData& part,
                                                                     glm::ivec2 firstPixel);

        // Copies everything and waits for the end. The uploader cannot be used after that.
        [[nodiscard]] std::expected<void, std::string> Finish(CommandQueue& commandQueue);

    private:
        ResourceUploader(ID3D12Device* device, D3D12MA::Allocator* allocator,
                         Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commandAllocator,
                         Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> commandList) noexcept;

        [[nodiscard]] std::expected<Microsoft::WRL::ComPtr<D3D12MA::Allocation>, std::string> AllocateBuffer(
            std::size_t size, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES state) const;

        ID3D12Device* m_device;
        D3D12MA::Allocator* m_allocator;
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_commandAllocator;
        Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commandList;

        // Kept until the card has copied from them.
        std::vector<Microsoft::WRL::ComPtr<D3D12MA::Allocation>> m_stagingBuffers;
    };
}
