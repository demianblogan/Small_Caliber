#pragma once

#include "Renderer/MeshData.h"
#include "Renderer/ResourceUploader.h"

#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // A 3D shape in the memory of the video card.
    class Mesh
    {
    public:
        // Tells a pipeline what a vertex consists of and where the vertex shader finds it.
        [[nodiscard]] static std::span<const D3D12_INPUT_ELEMENT_DESC> GetInputLayout() noexcept;

        // The mesh may be drawn after Finish() of the uploader.
        [[nodiscard]] static std::expected<Mesh, std::string> Create(ResourceUploader& uploader, const MeshData& data,
                                                                     std::string_view name);

        // A pipeline with GetInputLayout() must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList, UINT instanceCount) const;

    private:
        Mesh(Microsoft::WRL::ComPtr<D3D12MA::Allocation> vertexBuffer, Microsoft::WRL::ComPtr<D3D12MA::Allocation> indexBuffer,
             const MeshData& data) noexcept;

        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_vertexBuffer;
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_indexBuffer;
        D3D12_VERTEX_BUFFER_VIEW m_vertexBufferView{};
        D3D12_INDEX_BUFFER_VIEW m_indexBufferView{};
        UINT m_indexCount = 0;
    };
}
