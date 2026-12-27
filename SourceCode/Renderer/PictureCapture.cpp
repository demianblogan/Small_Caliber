#include "Renderer/PictureCapture.h"

#include "Renderer/DirectXError.h"

#include <directx/d3dx12_barriers.h>
#include <directx/d3dx12_core.h>

#include <cstddef>
#include <cstring>
#include <utility>

namespace SmallCaliber::Renderer
{
    using Microsoft::WRL::ComPtr;

    std::expected<PictureCapture, std::string> PictureCapture::Record(const Device& device,
                                                                      ID3D12GraphicsCommandList* commandList,
                                                                      ID3D12Resource* picture)
    {
        // The card wants the rows of a picture at certain distances from each other, so there may be gaps between them.
        const D3D12_RESOURCE_DESC description = picture->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
        UINT64 size = 0;
        device.GetDevice()->GetCopyableFootprints(&description, 0, 1, 0, &layout, nullptr, nullptr, &size);

        const D3D12MA::CALLOCATION_DESC allocationDescription(D3D12_HEAP_TYPE_READBACK);
        const CD3DX12_RESOURCE_DESC bufferDescription = CD3DX12_RESOURCE_DESC::Buffer(size);
        ComPtr<D3D12MA::Allocation> copy;
        const HRESULT result = device.GetAllocator()->CreateResource(
            &allocationDescription, &bufferDescription, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, &copy, IID_NULL, nullptr);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("CreateResource for the copy of the picture", result));

        copy->GetResource()->SetName(L"Copy of the picture");

        const auto beforeCopy =
            CD3DX12_RESOURCE_BARRIER::Transition(picture, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
        commandList->ResourceBarrier(1, &beforeCopy);

        const CD3DX12_TEXTURE_COPY_LOCATION source(picture, 0);
        const CD3DX12_TEXTURE_COPY_LOCATION target(copy->GetResource(), layout);
        commandList->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);

        const auto afterCopy =
            CD3DX12_RESOURCE_BARRIER::Transition(picture, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
        commandList->ResourceBarrier(1, &afterCopy);

        return PictureCapture(std::move(copy), layout);
    }

    PictureCapture::PictureCapture(ComPtr<D3D12MA::Allocation> copy, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout) noexcept
        : m_copy(std::move(copy))
        , m_layout(layout)
    {}

    std::expected<ImageData, std::string> PictureCapture::Read() const
    {
        constexpr std::size_t BytesPerPixel = 4;
        const std::size_t width = m_layout.Footprint.Width;
        const std::size_t height = m_layout.Footprint.Height;
        const std::size_t rowSize = width * BytesPerPixel;

        void* data = nullptr;
        const HRESULT result = m_copy->GetResource()->Map(0, nullptr, &data);
        if (FAILED(result))
            return std::unexpected(DescribeFailure("Map of the copy of the picture", result));

        ImageData image{.width = static_cast<int>(width), .height = static_cast<int>(height), .pixels = {}};
        image.pixels.resize(rowSize * height);
        for (std::size_t row = 0; row < height; ++row)
            std::memcpy(image.pixels.data() + row * rowSize,
                        static_cast<const std::byte*>(data) + row * m_layout.Footprint.RowPitch, rowSize);

        const CD3DX12_RANGE nothingIsWritten(0, 0);
        m_copy->GetResource()->Unmap(0, &nothingIsWritten);

        // The screen ignores the alpha, a program that shows the file would not.
        for (std::size_t alpha = BytesPerPixel - 1; alpha < image.pixels.size(); alpha += BytesPerPixel)
            image.pixels[alpha] = std::byte{255};

        return image;
    }
}
