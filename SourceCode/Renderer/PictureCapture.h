#pragma once

#include "Renderer/Device.h"
#include "Renderer/ImageData.h"

#include <expected>
#include <string>

namespace SmallCaliber::Renderer
{
    // Brings a finished picture from the video card back to ordinary memory, for a file.
    class PictureCapture
    {
    public:
        // Writes the commands that copy the picture, after everything has been drawn into it. It must have the format of the
        // swap chain, be ready to be shown, and is so again afterwards.
        [[nodiscard]] static std::expected<PictureCapture, std::string> Record(const Device& device,
                                                                               ID3D12GraphicsCommandList* commandList,
                                                                               ID3D12Resource* picture);

        // The video card must be done with the commands.
        [[nodiscard]] std::expected<ImageData, std::string> Read() const;

    private:
        PictureCapture(Microsoft::WRL::ComPtr<D3D12MA::Allocation> copy,
                       const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& layout) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_copy;
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT m_layout; // Where the rows of the picture lie in the copy
    };
}
