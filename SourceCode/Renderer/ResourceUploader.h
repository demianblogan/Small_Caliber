#pragma once

#include "Renderer/CommandQueue.h"
#include "Renderer/Device.h"
#include "Renderer/ImageData.h"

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

        // The same for a texture, which only pixel shaders may read. The mip levels start with the largest one.
        [[nodiscard]] std::expected<Microsoft::WRL::ComPtr<D3D12MA::Allocation>, std::string> CreateTexture(
            std::span<const ImageData> mipLevels, DXGI_FORMAT format, std::string_view name);

        // Copies everything and waits for the end. The uploader cannot be used after that.
        [[nodiscard]] std::expected<void, std::string> Finish(CommandQueue& commandQueue);

    private:
        ResourceUploader(D3D12MA::Allocator* allocator, Microsoft::WRL::ComPtr<ID3D12CommandAllocator> commandAllocator,
                         Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> commandList) noexcept;

        [[nodiscard]] std::expected<Microsoft::WRL::ComPtr<D3D12MA::Allocation>, std::string> AllocateBuffer(
            std::size_t size, D3D12_HEAP_TYPE heapType, D3D12_RESOURCE_STATES state) const;

        D3D12MA::Allocator* m_allocator;
        Microsoft::WRL::ComPtr<ID3D12CommandAllocator> m_commandAllocator;
        Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commandList;

        // Kept until the card has copied from them.
        std::vector<Microsoft::WRL::ComPtr<D3D12MA::Allocation>> m_stagingBuffers;
    };
}
