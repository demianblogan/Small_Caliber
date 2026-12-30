#pragma once

#include "Renderer/MeshData.h"
#include "Renderer/ResourceUploader.h"

#include <expected>
#include <span>
#include <string>
#include <string_view>

namespace SmallCaliber::Renderer
{
    // How much of a mesh a pass needs.
    enum class MeshDetail
    {
        Full,
        ShapeOnly, // Only the positions: much less work for passes without light
    };

    // A 3D shape in the memory of the video card.
    class Mesh
    {
    public:
        // Tells a pipeline what a vertex consists of and where the vertex shader finds it.
        [[nodiscard]] static std::span<const D3D12_INPUT_ELEMENT_DESC> GetInputLayout(MeshDetail detail) noexcept;

        // The mesh may be drawn after Finish() of the uploader.
        [[nodiscard]] static std::expected<Mesh, std::string> Create(ResourceUploader& uploader, const MeshData& data,
                                                                     std::string_view name);

        // A pipeline with GetInputLayout() of the same detail must be bound.
        void Draw(ID3D12GraphicsCommandList* commandList, MeshDetail detail, UINT instanceCount) const;

    private:
        // Where the triangles for one MeshDetail lie in the buffer.
        struct Triangles
        {
            D3D12_VERTEX_BUFFER_VIEW vertices{};
            D3D12_INDEX_BUFFER_VIEW indices{};
            UINT indexCount = 0;
        };

        Mesh(Microsoft::WRL::ComPtr<D3D12MA::Allocation> buffer, const Triangles& full, const Triangles& shape) noexcept;

        // One for everything: the memory comes in blocks of 64 KB, and many meshes are much smaller.
        Microsoft::WRL::ComPtr<D3D12MA::Allocation> m_buffer;
        Triangles m_full;
        Triangles m_shape;
    };
}
